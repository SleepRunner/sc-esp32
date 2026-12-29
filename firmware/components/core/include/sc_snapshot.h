// The state of the game, as the screens need it. Knows nothing about protobuf.
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define SC_NAME_LEN 64
#define SC_PATH_LEN 96
#define SC_ANNUNCIATORS 10
#define SC_POWER_GROUPS 9

typedef struct {
    bool has;
    float current, max;
} sc_gauge_t;

typedef struct {
    bool has;
    float value;
} sc_optf_t;

typedef enum { SC_GAME_UNKNOWN, SC_GAME_FRONT_END, SC_GAME_LOADING, SC_GAME_IN_GAME } sc_game_state_t;
typedef enum { SC_MODE_NONE, SC_MODE_NAV, SC_MODE_SCM, SC_MODE_STEALTH } sc_master_mode_t;
typedef enum { SC_DEPLOY_NONE, SC_DEPLOY_RETRACTED, SC_DEPLOY_DEPLOYING, SC_DEPLOY_DEPLOYED, SC_DEPLOY_RETRACTING } sc_deploy_t;
typedef enum { SC_QT_NONE, SC_QT_OFF, SC_QT_IDLE, SC_QT_ALIGNING, SC_QT_TRAVELING, SC_QT_COOLDOWN } sc_qt_state_t;
typedef enum { SC_LOCO_NONE, SC_LOCO_FOOT, SC_LOCO_EVA, SC_LOCO_SEATED } sc_loco_t;
typedef enum { SC_ANN_NONE, SC_ANN_NOMINAL, SC_ANN_OFF, SC_ANN_MINOR_FLASH, SC_ANN_MINOR, SC_ANN_MAJOR_FLASH, SC_ANN_MAJOR } sc_ann_t;
typedef enum { SC_LIFE_ALIVE, SC_LIFE_DOWNED, SC_LIFE_DEAD } sc_life_state_t;

// Bits of sc_snapshot_t.events.
enum { SC_EV_REVIVED = 1, SC_EV_DEAD = 2, SC_EV_DOWNED = 4 };

typedef struct {
    bool has_header;
    uint64_t sequence;
    bool has_game;
    sc_game_state_t game_state;

    // Ship: valid only when has_vehicle.
    bool has_vehicle;
    char ship[SC_NAME_LEN];
    sc_optf_t hull, shields, hydrogen, quantum_fuel, altitude, speed, boost, g_force;
    float faces[4]; // front, back, left, right
    uint8_t face_count;
    bool has_mode, mode_spooled;
    sc_master_mode_t mode;
    sc_deploy_t gear;
    bool has_ann;
    sc_ann_t ann[SC_ANNUNCIATORS];
    bool has_power;
    uint8_t power_on;
    bool has_doors, doors_open, doors_locked;
    bool lights;
    bool has_qt;
    sc_qt_state_t qt;
    float qt_spool, qt_calibration;
    sc_optf_t qt_eta;
    char qt_destination[SC_NAME_LEN];
    bool has_weapons;
    uint8_t weapons_ready, weapons_total;

    // Character: valid only when has_actor.
    bool has_actor;
    char player[SC_NAME_LEN];
    sc_loco_t loco;
    sc_gauge_t health, oxygen, hunger, thirst, body_temp;
    bool has_vitals, has_env, has_state;
    float heart_rate, gravity, pressure, outside_temp;
    bool breathable;
    int64_t balance;
    uint32_t crime_stat;
    char place[SC_NAME_LEN]; // innermost location
    char path[SC_PATH_LEN];  // everything above it, "Stanton › microTech"
    char jurisdiction[SC_NAME_LEN];
    bool has_location, armistice;
    uint8_t events; // SC_EV_* seen in this frame; the last one wins, so it is kept separately
    uint8_t last_event;
    sc_life_state_t life; // filled by sc_life_update
} sc_snapshot_t;

// Decodes one TelemetryStreamResponse. Returns false, with *out unspecified, on damaged input.
// Unknown fields are skipped; long text is cut at a character boundary.
bool sc_snapshot_decode(const uint8_t *data, size_t len, sc_snapshot_t *out);

// Copies UTF-8 text, cutting it at a character boundary when it does not fit.
void sc_utf8_copy(char *dst, size_t cap, const char *src, size_t len);

typedef struct {
    sc_life_state_t state;
    float lowest_health;
} sc_life_t;

// Folds a frame into the character's life state and stores the result in snap->life.
void sc_life_update(sc_life_t *life, sc_snapshot_t *snap);
