#include "sc_grpc_client.h"

#include <errno.h>
#include <fcntl.h>
#include <netdb.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <unistd.h>

#include "nghttp2/nghttp2.h"
#include "sc_grpc_frame.h"

#define POLL_MS 200
#define CONNECT_POLLS 25  // 5 s
#define SETTINGS_POLLS 25 // 5 s
#define PATH "/sc.game.telemetry.v1.GameTelemetryService/TelemetryStream"

typedef struct {
    int fd;
    const sc_grpc_callbacks_t *cb;
    void *ctx;
    sc_grpc_rx_t *rx;
    bool open, done, broken, http_ok;
    int status;
    size_t request_sent;
} call_t;

static nghttp2_ssize on_send(nghttp2_session *s, const uint8_t *data, size_t len, int flags, void *user)
{
    (void)s;
    (void)flags;
    call_t *c = user;
    ssize_t n = send(c->fd, data, len, 0);
    if (n >= 0) return n;
    return errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR ? NGHTTP2_ERR_WOULDBLOCK : NGHTTP2_ERR_CALLBACK_FAILURE;
}

static int on_frame(nghttp2_session *s, const nghttp2_frame *f, void *user)
{
    (void)s;
    call_t *c = user;
    if (f->hd.type == NGHTTP2_SETTINGS && !(f->hd.flags & NGHTTP2_FLAG_ACK) && !c->open) {
        c->open = true;
        c->cb->opened(c->ctx);
    }
    if (f->hd.type == NGHTTP2_GOAWAY) c->done = c->done || f->goaway.last_stream_id == 0;
    return 0;
}

static int on_header(nghttp2_session *s, const nghttp2_frame *f, const uint8_t *name, size_t nl,
                     const uint8_t *value, size_t vl, uint8_t flags, void *user)
{
    (void)s;
    (void)f;
    (void)flags;
    call_t *c = user;
    char num[8] = "";
    memcpy(num, value, vl < sizeof num - 1 ? vl : sizeof num - 1);
    if (nl == 7 && !memcmp(name, ":status", 7)) c->http_ok = !strcmp(num, "200");
    if (nl == 11 && !memcmp(name, "grpc-status", 11)) c->status = atoi(num);
    return 0;
}

static int on_data(nghttp2_session *s, uint8_t flags, int32_t id, const uint8_t *data, size_t len, void *user)
{
    (void)s;
    (void)flags;
    (void)id;
    call_t *c = user;
    if (c->http_ok && !c->broken && !sc_grpc_rx_feed(c->rx, data, len, c->cb->message, c->ctx)) c->broken = true;
    return 0;
}

static int on_close(nghttp2_session *s, int32_t id, uint32_t error, void *user)
{
    (void)s;
    (void)id;
    (void)error;
    ((call_t *)user)->done = true;
    return 0;
}

// The request is an empty message: a zero flag and a zero length.
static nghttp2_ssize read_request(nghttp2_session *s, int32_t id, uint8_t *buf, size_t cap, uint32_t *flags,
                                  nghttp2_data_source *src, void *user)
{
    (void)s;
    (void)id;
    (void)src;
    call_t *c = user;
    size_t n = 5 - c->request_sent;
    if (n > cap) n = cap;
    memset(buf, 0, n);
    c->request_sent += n;
    if (c->request_sent == 5) *flags |= NGHTTP2_DATA_FLAG_EOF;
    return (nghttp2_ssize)n;
}

static int wait_fd(int fd, bool write)
{
    fd_set r, w;
    FD_ZERO(&r);
    FD_ZERO(&w);
    FD_SET(fd, &r);
    if (write) FD_SET(fd, &w);
    struct timeval tv = {0, POLL_MS * 1000};
    return select(fd + 1, &r, &w, NULL, &tv);
}

static int dial(const sc_grpc_target_t *t, const sc_grpc_callbacks_t *cb, void *ctx)
{
    char port[6];
    snprintf(port, sizeof port, "%u", t->port);
    struct addrinfo hints = {.ai_family = AF_INET, .ai_socktype = SOCK_STREAM}, *ai = NULL;
    if (getaddrinfo(t->host, port, &hints, &ai) || !ai) return -1;
    int fd = socket(ai->ai_family, ai->ai_socktype, ai->ai_protocol);
    if (fd < 0) {
        freeaddrinfo(ai);
        return -1;
    }
    fcntl(fd, F_SETFL, fcntl(fd, F_GETFL, 0) | O_NONBLOCK);
    int r = connect(fd, ai->ai_addr, ai->ai_addrlen);
    freeaddrinfo(ai);
    if (r && errno != EINPROGRESS) goto fail;
    for (int i = 0;; i++) {
        if (i == CONNECT_POLLS || !cb->keep_going(ctx)) goto fail;
        fd_set w;
        FD_ZERO(&w);
        FD_SET(fd, &w);
        struct timeval tv = {0, POLL_MS * 1000};
        if (select(fd + 1, NULL, &w, NULL, &tv) > 0) break;
    }
    int err = 0;
    socklen_t el = sizeof err;
    if (getsockopt(fd, SOL_SOCKET, SO_ERROR, &err, &el) || err) goto fail;

    // A PC that lost power never closes its side: 10 s of silence and 10 probes find that out.
    int on = 1, idle = 10, interval = 2, count = 10;
    setsockopt(fd, SOL_SOCKET, SO_KEEPALIVE, &on, sizeof on);
    setsockopt(fd, IPPROTO_TCP, TCP_KEEPIDLE, &idle, sizeof idle);
    setsockopt(fd, IPPROTO_TCP, TCP_KEEPINTVL, &interval, sizeof interval);
    setsockopt(fd, IPPROTO_TCP, TCP_KEEPCNT, &count, sizeof count);
    setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &on, sizeof on);
    return fd;
fail:
    close(fd);
    return -1;
}

static nghttp2_session *start(call_t *c, const sc_grpc_target_t *t)
{
    nghttp2_session_callbacks *cbs;
    nghttp2_session *s = NULL;
    if (nghttp2_session_callbacks_new(&cbs)) return NULL;
    nghttp2_session_callbacks_set_send_callback2(cbs, on_send);
    nghttp2_session_callbacks_set_on_frame_recv_callback(cbs, on_frame);
    nghttp2_session_callbacks_set_on_header_callback(cbs, on_header);
    nghttp2_session_callbacks_set_on_data_chunk_recv_callback(cbs, on_data);
    nghttp2_session_callbacks_set_on_stream_close_callback(cbs, on_close);
    int r = nghttp2_session_client_new(&s, cbs, c);
    nghttp2_session_callbacks_del(cbs);
    if (r) return NULL;

    char authority[80], bearer[140];
    snprintf(authority, sizeof authority, "%s:%u", t->host, t->port);
    snprintf(bearer, sizeof bearer, "Bearer %s", t->passphrase);
#define NV(n, v, f) {(uint8_t *)(n), (uint8_t *)(v), strlen(n), strlen(v), (f)}
    nghttp2_nv nv[] = {
        NV(":method", "POST", 0),
        NV(":scheme", "http", 0),
        NV(":path", PATH, 0),
        NV(":authority", authority, 0),
        NV("te", "trailers", 0),
        NV("content-type", "application/grpc", 0),
        NV("user-agent", "sc-companion/1.0", 0),
        NV("authorization", bearer, NGHTTP2_NV_FLAG_NO_INDEX),
    };
#undef NV
    size_t count = sizeof nv / sizeof *nv - (t->passphrase[0] ? 0 : 1);
    nghttp2_data_provider2 body = {.read_callback = read_request};
    nghttp2_settings_entry no_push = {NGHTTP2_SETTINGS_ENABLE_PUSH, 0};
    if (nghttp2_submit_settings(s, NGHTTP2_FLAG_NONE, &no_push, 1) ||
        nghttp2_submit_request2(s, NULL, nv, count, &body, NULL) < 0) {
        nghttp2_session_del(s);
        return NULL;
    }
    return s;
}

int sc_grpc_telemetry_stream(const sc_grpc_target_t *target, const sc_grpc_callbacks_t *cb, void *ctx)
{
    call_t c = {.cb = cb, .ctx = ctx, .status = SC_GRPC_NO_STATUS};
    c.fd = dial(target, cb, ctx);
    if (c.fd < 0) return SC_GRPC_NO_STATUS;
    nghttp2_session *s = NULL;
    c.rx = malloc(sizeof *c.rx);
    if (!c.rx) goto out;
    sc_grpc_rx_reset(c.rx);
    s = start(&c, target);
    if (!s) goto out;

    int silent = 0;
    while (!c.done && !c.broken && cb->keep_going(ctx)) {
        if (nghttp2_session_send(s)) break;
        int n = wait_fd(c.fd, nghttp2_session_want_write(s));
        if (n < 0 && errno != EINTR) break;
        if (n <= 0) {
            if (!c.open && ++silent >= SETTINGS_POLLS) break; // something else listens on this port
            continue;
        }
        uint8_t buf[1460];
        ssize_t got = recv(c.fd, buf, sizeof buf, 0);
        if (got == 0 || (got < 0 && errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR)) break;
        if (got > 0 && nghttp2_session_mem_recv2(s, buf, (size_t)got) < 0) break;
    }
out:
    nghttp2_session_del(s);
    free(c.rx);
    close(c.fd);
    return c.status;
}
