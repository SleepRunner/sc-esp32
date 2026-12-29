#include "sc_snapshot.h"

#include <math.h>
#include <string.h>

#include "pb_decode.h"
#include "sc/game/telemetry/v1/api.pb.h"

#define T(name) sc_game_telemetry_v1_##name##_tag

typedef bool (*field_fn)(pb_istream_t *s, pb_wire_type_t wt, uint32_t tag, void *ctx);

// Calls fn for every field. fn must consume the field, or call skip().
static bool each_field(pb_istream_t *s, field_fn fn, void *ctx)
{
    while (s->bytes_left) {
        pb_wire_type_t wt;
        uint32_t tag;
        bool eof;
        if (!pb_decode_tag(s, &wt, &tag, &eof)) return eof;
        if (!fn(s, wt, tag, ctx)) return false;
    }
    return true;
}

static bool skip(pb_istream_t *s, pb_wire_type_t wt) { return pb_skip_field(s, wt); }

static bool sub(pb_istream_t *s, pb_wire_type_t wt, field_fn fn, void *ctx)
{
    if (wt != PB_WT_STRING) return skip(s, wt);
    pb_istream_t in;
    if (!pb_make_string_substream(s, &in)) return false;
    bool ok = each_field(&in, fn, ctx);
    return pb_close_string_substream(s, &in) && ok;
}

static bool rd_f(pb_istream_t *s, pb_wire_type_t wt, float *v)
{
    if (wt != PB_WT_32BIT) return skip(s, wt);
    float f;
    if (!pb_decode_fixed32(s, &f)) return false;
    *v = isfinite(f) ? f : 0.0f;
    return true;
}

static bool rd_opt(pb_istream_t *s, pb_wire_type_t wt, sc_optf_t *v)
{
    if (wt != PB_WT_32BIT) return skip(s, wt);
    float f;
    if (!pb_decode_fixed32(s, &f)) return false;
    v->has = isfinite(f);
    v->value = v->has ? f : 0.0f;
    return true;
}

static bool rd_u(pb_istream_t *s, pb_wire_type_t wt, uint64_t *v)
{
    return wt == PB_WT_VARINT ? pb_decode_varint(s, v) : skip(s, wt);
}

static bool rd_b(pb_istream_t *s, pb_wire_type_t wt, bool *v)
{
    uint64_t u = *v;
    if (!rd_u(s, wt, &u)) return false;
    *v = u != 0;
    return true;
}

// Values this firmware does not know become 0, "none".
static bool rd_enum(pb_istream_t *s, pb_wire_type_t wt, int max, int *v)
{
    uint64_t u = (uint64_t)*v;
    if (!rd_u(s, wt, &u)) return false;
    *v = u <= (uint64_t)max ? (int)u : 0;
    return true;
}
#define ENUM(field, max)                           \
    do {                                           \
        int e_ = (int)(field);                     \
        if (!rd_enum(s, wt, (max), &e_)) return false; \
        (field) = e_;                              \
        return true;                               \
    } while (0)

void sc_utf8_copy(char *dst, size_t cap, const char *src, size_t len)
{
    size_t n = len < cap - 1 ? len : cap - 1;
    if (n < len)
        while (n > 0 && ((uint8_t)src[n] & 0xC0) == 0x80) n--;
    memcpy(dst, src, n);
    dst[n] = '\0';
}

static bool rd_str(pb_istream_t *s, pb_wire_type_t wt, char *dst, size_t cap)
{
    if (wt != PB_WT_STRING) return skip(s, wt);
    pb_istream_t in;
    if (!pb_make_string_substream(s, &in)) return false;
    char buf[SC_PATH_LEN + 4];
    size_t n = in.bytes_left < sizeof buf ? in.bytes_left : sizeof buf;
    if (!pb_read(&in, (pb_byte_t *)buf, n)) return false;
    // When the text went on, buf is longer than cap and sc_utf8_copy finds the boundary.
    sc_utf8_copy(dst, cap, buf, n);
    return pb_close_string_substream(s, &in);
}

static bool f_gauge(pb_istream_t *s, pb_wire_type_t wt, uint32_t tag, void *ctx)
{
    sc_gauge_t *g = ctx;
    switch (tag) {
    case T(Gauge_current): return rd_f(s, wt, &g->current);
    case T(Gauge_max): return rd_f(s, wt, &g->max);
    default: return skip(s, wt);
    }
}

static bool rd_gauge(pb_istream_t *s, pb_wire_type_t wt, sc_gauge_t *g)
{
    if (wt == PB_WT_STRING) g->has = true;
    return sub(s, wt, f_gauge, g);
}

static bool f_boost(pb_istream_t *s, pb_wire_type_t wt, uint32_t tag, void *ctx)
{
    return tag == T(VehicleThrusterBoost_reserves) ? rd_f(s, wt, &((sc_snapshot_t *)ctx)->boost.value) : skip(s, wt);
}

static bool f_instruments(pb_istream_t *s, pb_wire_type_t wt, uint32_t tag, void *ctx)
{
    sc_snapshot_t *o = ctx;
    switch (tag) {
    case T(VehicleFlightInstruments_speed): return rd_f(s, wt, &o->speed.value);
    case T(VehicleFlightInstruments_hydrogen_fuel): return rd_f(s, wt, &o->hydrogen.value);
    case T(VehicleFlightInstruments_quantum_fuel): return rd_opt(s, wt, &o->quantum_fuel);
    case T(VehicleFlightInstruments_altitude): return rd_opt(s, wt, &o->altitude);
    case T(VehicleFlightInstruments_g_meter): {
        sc_gauge_t g = {0};
        if (!rd_gauge(s, wt, &g)) return false;
        o->g_force = (sc_optf_t){g.has, g.current};
        return true;
    }
    case T(VehicleFlightInstruments_boost): o->boost.has = true; return sub(s, wt, f_boost, o);
    default: return skip(s, wt);
    }
}

static bool f_flight_state(pb_istream_t *s, pb_wire_type_t wt, uint32_t tag, void *ctx)
{
    sc_snapshot_t *o = ctx;
    if (tag == T(VehicleFlightState_gear)) ENUM(o->gear, SC_DEPLOY_RETRACTING);
    return skip(s, wt);
}

static bool f_flight(pb_istream_t *s, pb_wire_type_t wt, uint32_t tag, void *ctx)
{
    sc_snapshot_t *o = ctx;
    switch (tag) {
    case T(VehicleFlight_state): return sub(s, wt, f_flight_state, o);
    case T(VehicleFlight_instruments):
        // These are plain fields: when the message is there, a missing one is a real zero.
        o->speed.has = o->hydrogen.has = true;
        return sub(s, wt, f_instruments, o);
    default: return skip(s, wt);
    }
}

static bool f_power(pb_istream_t *s, pb_wire_type_t wt, uint32_t tag, void *ctx)
{
    if (tag < 1 || tag > SC_POWER_GROUPS) return skip(s, wt);
    bool on = false;
    if (!rd_b(s, wt, &on)) return false;
    ((sc_snapshot_t *)ctx)->power_on += on;
    return true;
}

static bool f_ann(pb_istream_t *s, pb_wire_type_t wt, uint32_t tag, void *ctx)
{
    sc_snapshot_t *o = ctx;
    if (tag < 1 || tag > SC_ANNUNCIATORS) return skip(s, wt);
    ENUM(o->ann[tag - 1], SC_ANN_MAJOR);
}

static bool f_doors(pb_istream_t *s, pb_wire_type_t wt, uint32_t tag, void *ctx)
{
    sc_snapshot_t *o = ctx;
    uint64_t v = 0;
    if (tag != T(VehicleDoorState_open_state) && tag != T(VehicleDoorState_lock_state)) return skip(s, wt);
    if (!rd_u(s, wt, &v)) return false;
    if (tag == T(VehicleDoorState_open_state)) {
        o->has_doors = v == 1 || v == 2;
        o->doors_open = v == 1;
    } else {
        o->doors_locked = v == 2;
    }
    return true;
}

static bool add_face(sc_snapshot_t *o, pb_istream_t *s)
{
    float f;
    if (!pb_decode_fixed32(s, &f)) return false;
    if (o->face_count < 4) o->faces[o->face_count++] = isfinite(f) ? f : 0.0f;
    return true;
}

static bool f_shields(pb_istream_t *s, pb_wire_type_t wt, uint32_t tag, void *ctx)
{
    sc_snapshot_t *o = ctx;
    if (tag == T(VehicleShields_level)) return rd_f(s, wt, &o->shields.value);
    if (tag != T(VehicleShields_faces)) return skip(s, wt);
    if (wt == PB_WT_32BIT) return add_face(o, s);
    if (wt != PB_WT_STRING) return skip(s, wt);
    pb_istream_t in;
    if (!pb_make_string_substream(s, &in)) return false;
    while (in.bytes_left)
        if (!add_face(o, &in)) return false;
    return pb_close_string_substream(s, &in);
}

static bool f_mode(pb_istream_t *s, pb_wire_type_t wt, uint32_t tag, void *ctx)
{
    sc_snapshot_t *o = ctx;
    if (tag == T(VehicleMasterModeState_mode)) ENUM(o->mode, SC_MODE_STEALTH);
    if (tag == T(VehicleMasterModeState_spooled)) return rd_b(s, wt, &o->mode_spooled);
    return skip(s, wt);
}

typedef struct {
    char *dst;
    size_t cap;
} text_t;

static bool f_location_name(pb_istream_t *s, pb_wire_type_t wt, uint32_t tag, void *ctx)
{
    text_t *t = ctx;
    return tag == T(LocationName_display_name) ? rd_str(s, wt, t->dst, t->cap) : skip(s, wt);
}

static bool f_qt(pb_istream_t *s, pb_wire_type_t wt, uint32_t tag, void *ctx)
{
    sc_snapshot_t *o = ctx;
    switch (tag) {
    case T(VehicleQuantumTravel_state): ENUM(o->qt, SC_QT_COOLDOWN);
    case T(VehicleQuantumTravel_spool_ratio): return rd_f(s, wt, &o->qt_spool);
    case T(VehicleQuantumTravel_calibration_ratio): return rd_f(s, wt, &o->qt_calibration);
    case T(VehicleQuantumTravel_eta_seconds): return rd_opt(s, wt, &o->qt_eta);
    case T(VehicleQuantumTravel_destination):
        return sub(s, wt, f_location_name, &(text_t){o->qt_destination, sizeof o->qt_destination});
    default: return skip(s, wt);
    }
}

static bool f_vehicle_state(pb_istream_t *s, pb_wire_type_t wt, uint32_t tag, void *ctx)
{
    sc_snapshot_t *o = ctx;
    switch (tag) {
    case T(VehicleState_name): return rd_str(s, wt, o->ship, sizeof o->ship);
    case T(VehicleState_lights_enabled): return rd_b(s, wt, &o->lights);
    case T(VehicleState_doors): return sub(s, wt, f_doors, o);
    case T(VehicleState_annunciators): o->has_ann = true; return sub(s, wt, f_ann, o);
    case T(VehicleState_flight): return sub(s, wt, f_flight, o);
    case T(VehicleState_power): o->has_power = true; return sub(s, wt, f_power, o);
    case T(VehicleState_shields): o->shields.has = true; return sub(s, wt, f_shields, o);
    case T(VehicleState_health): return rd_opt(s, wt, &o->hull);
    case T(VehicleState_master_mode): o->has_mode = true; return sub(s, wt, f_mode, o);
    case T(VehicleState_quantum_travel): o->has_qt = true; return sub(s, wt, f_qt, o);
    default: return skip(s, wt);
    }
}

static bool f_vehicle(pb_istream_t *s, pb_wire_type_t wt, uint32_t tag, void *ctx)
{
    return tag == T(VehicleFrame_state) ? sub(s, wt, f_vehicle_state, ctx) : skip(s, wt);
}

static bool f_weapon(pb_istream_t *s, pb_wire_type_t wt, uint32_t tag, void *ctx)
{
    return tag == T(WeaponState_ready_to_fire) ? rd_b(s, wt, ctx) : skip(s, wt);
}

static bool f_weapons(pb_istream_t *s, pb_wire_type_t wt, uint32_t tag, void *ctx)
{
    sc_snapshot_t *o = ctx;
    if (tag != T(WeaponsFrame_weapons)) return skip(s, wt);
    bool ready = false;
    if (!sub(s, wt, f_weapon, &ready)) return false;
    if (o->weapons_total < UINT8_MAX) {
        o->weapons_total++;
        o->weapons_ready += ready;
    }
    return true;
}

static bool f_vitals(pb_istream_t *s, pb_wire_type_t wt, uint32_t tag, void *ctx)
{
    sc_snapshot_t *o = ctx;
    switch (tag) {
    case T(ActorVitals_health): return rd_gauge(s, wt, &o->health);
    case T(ActorVitals_oxygen): return rd_gauge(s, wt, &o->oxygen);
    case T(ActorVitals_hunger): return rd_gauge(s, wt, &o->hunger);
    case T(ActorVitals_thirst): return rd_gauge(s, wt, &o->thirst);
    case T(ActorVitals_body_temperature): return rd_gauge(s, wt, &o->body_temp);
    case T(ActorVitals_heart_rate): return rd_f(s, wt, &o->heart_rate);
    case T(ActorVitals_gravity): return rd_f(s, wt, &o->gravity);
    case T(ActorVitals_pressure): return rd_f(s, wt, &o->pressure);
    default: return skip(s, wt);
    }
}

static void push_place(sc_snapshot_t *o, const char *name)
{
    if (!name[0]) return;
    if (o->place[0]) {
        size_t used = strlen(o->path);
        const char *sep = used ? " \xE2\x80\xBA " : "";
        if (used + strlen(sep) + 4 < sizeof o->path) {
            strcpy(o->path + used, sep);
            used += strlen(sep);
            sc_utf8_copy(o->path + used, sizeof o->path - used, o->place, strlen(o->place));
        }
    }
    strcpy(o->place, name);
}

static bool f_location(pb_istream_t *s, pb_wire_type_t wt, uint32_t tag, void *ctx)
{
    sc_snapshot_t *o = ctx;
    switch (tag) {
    case T(ActorLocation_hierarchy): {
        char name[SC_NAME_LEN] = "";
        if (!sub(s, wt, f_location_name, &(text_t){name, sizeof name})) return false;
        push_place(o, name);
        return true;
    }
    case T(ActorLocation_jurisdiction):
        return sub(s, wt, f_location_name, &(text_t){o->jurisdiction, sizeof o->jurisdiction});
    case T(ActorLocation_armistice_zone): return rd_b(s, wt, &o->armistice);
    default: return skip(s, wt);
    }
}

static bool f_actor_state(pb_istream_t *s, pb_wire_type_t wt, uint32_t tag, void *ctx)
{
    sc_snapshot_t *o = ctx;
    uint64_t v = 0;
    switch (tag) {
    case T(ActorState_locomotion): ENUM(o->loco, SC_LOCO_SEATED);
    case T(ActorState_uec_balance):
        if (!rd_u(s, wt, &v)) return false;
        o->balance = (int64_t)v;
        return true;
    case T(ActorState_crime_stat):
        if (!rd_u(s, wt, &v)) return false;
        o->crime_stat = (uint32_t)v;
        return true;
    case T(ActorState_location): o->has_location = true; return sub(s, wt, f_location, o);
    case T(ActorState_player_name): return rd_str(s, wt, o->player, sizeof o->player);
    default: return skip(s, wt);
    }
}

static bool f_env(pb_istream_t *s, pb_wire_type_t wt, uint32_t tag, void *ctx)
{
    sc_snapshot_t *o = ctx;
    switch (tag) {
    case T(ActorEnvironment_external_temperature): return rd_f(s, wt, &o->outside_temp);
    case T(ActorEnvironment_breathable_atmosphere): return rd_b(s, wt, &o->breathable);
    default: return skip(s, wt);
    }
}

static bool f_actor(pb_istream_t *s, pb_wire_type_t wt, uint32_t tag, void *ctx)
{
    sc_snapshot_t *o = ctx;
    switch (tag) {
    case T(ActorFrame_vitals): o->has_vitals = true; return sub(s, wt, f_vitals, o);
    case T(ActorFrame_state): o->has_state = true; return sub(s, wt, f_actor_state, o);
    case T(ActorFrame_environment): o->has_env = true; return sub(s, wt, f_env, o);
    default: return skip(s, wt);
    }
}

static bool f_event(pb_istream_t *s, pb_wire_type_t wt, uint32_t tag, void *ctx)
{
    sc_snapshot_t *o = ctx;
    uint64_t v = 0;
    if (tag != T(GameEvent_type)) return skip(s, wt);
    if (!rd_u(s, wt, &v)) return false;
    uint8_t ev = 0;
    switch (v) {
    case sc_game_telemetry_v1_GameEvent_GameEventType_GAME_EVENT_TYPE_ACTOR_SPAWN:
    case sc_game_telemetry_v1_GameEvent_GameEventType_GAME_EVENT_TYPE_ACTOR_RESPAWN: ev = SC_EV_REVIVED; break;
    case sc_game_telemetry_v1_GameEvent_GameEventType_GAME_EVENT_TYPE_ACTOR_DEAD: ev = SC_EV_DEAD; break;
    case sc_game_telemetry_v1_GameEvent_GameEventType_GAME_EVENT_TYPE_ACTOR_DOWNED: ev = SC_EV_DOWNED; break;
    }
    if (ev) o->last_event = ev;
    o->events |= ev;
    return true;
}

static bool f_events(pb_istream_t *s, pb_wire_type_t wt, uint32_t tag, void *ctx)
{
    return tag == T(EventsFrame_events) ? sub(s, wt, f_event, ctx) : skip(s, wt);
}

static bool f_header(pb_istream_t *s, pb_wire_type_t wt, uint32_t tag, void *ctx)
{
    return tag == T(FrameHeader_sequence) ? rd_u(s, wt, &((sc_snapshot_t *)ctx)->sequence) : skip(s, wt);
}

static bool f_game(pb_istream_t *s, pb_wire_type_t wt, uint32_t tag, void *ctx)
{
    sc_snapshot_t *o = ctx;
    if (tag == T(GameFrame_state)) ENUM(o->game_state, SC_GAME_IN_GAME);
    return skip(s, wt);
}

static bool f_frame(pb_istream_t *s, pb_wire_type_t wt, uint32_t tag, void *ctx)
{
    sc_snapshot_t *o = ctx;
    switch (tag) {
    case T(TelemetryStreamResponse_header): o->has_header = true; return sub(s, wt, f_header, o);
    case T(TelemetryStreamResponse_vehicle): o->has_vehicle = true; return sub(s, wt, f_vehicle, o);
    case T(TelemetryStreamResponse_weapons): o->has_weapons = true; return sub(s, wt, f_weapons, o);
    case T(TelemetryStreamResponse_events): return sub(s, wt, f_events, o);
    case T(TelemetryStreamResponse_actor): o->has_actor = true; return sub(s, wt, f_actor, o);
    case T(TelemetryStreamResponse_game): o->has_game = true; return sub(s, wt, f_game, o);
    default: return skip(s, wt);
    }
}

bool sc_snapshot_decode(const uint8_t *data, size_t len, sc_snapshot_t *out)
{
    memset(out, 0, sizeof *out);
    pb_istream_t s = pb_istream_from_buffer(data, len);
    return each_field(&s, f_frame, out);
}

void sc_life_update(sc_life_t *life, sc_snapshot_t *snap)
{
    if (!snap->has_actor) {
        *life = (sc_life_t){0};
    } else if (snap->last_event == SC_EV_REVIVED) {
        life->state = SC_LIFE_ALIVE;
    } else if (snap->last_event == SC_EV_DEAD) {
        life->state = SC_LIFE_DEAD;
    } else if (snap->last_event == SC_EV_DOWNED) {
        life->state = SC_LIFE_DOWNED;
        life->lowest_health = snap->health.current;
    } else if (life->state == SC_LIFE_DOWNED && snap->health.has) {
        // The game sends no "revived" event: health going up again is the sign.
        if (snap->health.current < life->lowest_health) life->lowest_health = snap->health.current;
        else if (snap->health.current > life->lowest_health + 0.01f * snap->health.max) life->state = SC_LIFE_ALIVE;
    }
    snap->life = life->state;
}
