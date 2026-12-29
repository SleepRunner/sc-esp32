// Every text of the interface, in both languages.
#pragma once

typedef enum { SC_LANG_EN, SC_LANG_RU, SC_LANG_COUNT } sc_lang_t;

// X(id, English, Russian)
#define SC_TEXTS(X) \
    X(SHIP, "Ship", "Корабль") \
    X(SYSTEMS, "Systems", "Системы") \
    X(PILOT, "Character", "Персонаж") \
    X(LOCATION, "Location", "Локация") \
    X(HULL, "HULL", "КОРПУС") \
    X(SHIELDS, "SHIELDS", "ЩИТЫ") \
    X(HYDROGEN, "HYDROGEN", "ВОДОРОД") \
    X(QUANTUM, "QUANTUM", "КВАНТ") \
    X(SPEED, "SPEED", "СКОРОСТЬ") \
    X(ALTITUDE, "ALTITUDE", "ВЫСОТА") \
    X(GEAR, "GEAR", "ШАССИ") \
    X(BOOST, "BOOST", "ФОРСАЖ") \
    X(G_FORCE, "G-FORCE", "ПЕРЕГРУЗКА") \
    X(WEAPONS, "WEAPONS", "ОРУДИЯ") \
    X(GEAR_UP, "UP", "УБРАНО") \
    X(GEAR_DOWN, "DOWN", "ВЫПУЩЕНО") \
    X(GEAR_MOVING, "MOVING", "В ДВИЖЕНИИ") \
    X(MODE_NAV, "NAV", "NAV") \
    X(MODE_SCM, "SCM", "SCM") \
    X(MODE_STEALTH, "STEALTH", "СТЕЛС") \
    X(SHIELD_FACES, "SHIELD FACES", "ГРАНИ ЩИТА") \
    X(DOORS, "DOORS", "ДВЕРИ") \
    X(DOORS_OPEN, "OPEN", "ОТКРЫТЫ") \
    X(DOORS_CLOSED, "CLOSED", "ЗАКРЫТЫ") \
    X(DOORS_LOCKED, "LOCKED", "ЗАПЕРТЫ") \
    X(LIGHTS, "LIGHTS", "СВЕТ") \
    X(ON, "ON", "ВКЛ") \
    X(OFF, "OFF", "ВЫКЛ") \
    X(POWER, "POWER", "ПИТАНИЕ") \
    X(QT_OFF, "OFF", "ВЫКЛЮЧЕН") \
    X(QT_IDLE, "READY", "ГОТОВ") \
    X(QT_ALIGNING, "ALIGNING", "НАВЕДЕНИЕ") \
    X(QT_TRAVELING, "TRAVELING", "В ПРЫЖКЕ") \
    X(QT_COOLDOWN, "COOLDOWN", "ОСТЫВАНИЕ") \
    X(HEALTH, "HEALTH", "ЗДОРОВЬЕ") \
    X(OXYGEN, "OXYGEN", "КИСЛОРОД") \
    X(THIRST, "THIRST", "ЖАЖДА") \
    X(HUNGER, "HUNGER", "ГОЛОД") \
    X(HEART_RATE, "HEART RATE", "ПУЛЬС") \
    X(BODY_TEMP, "BODY TEMP", "ТЕМП. ТЕЛА") \
    X(OUTSIDE, "OUTSIDE", "СНАРУЖИ") \
    X(AIR, "AIR", "ВОЗДУХ") \
    X(AIR_SAFE, "SAFE", "ПРИГОДЕН") \
    X(AIR_UNSAFE, "UNSAFE", "ОПАСЕН") \
    X(GRAVITY, "GRAVITY", "ГРАВИТАЦИЯ") \
    X(PRESSURE, "PRESSURE", "ДАВЛЕНИЕ") \
    X(ON_FOOT, "ON FOOT", "ПЕШКОМ") \
    X(EVA, "EVA", "EVA") \
    X(SEATED, "SEATED", "В КРЕСЛЕ") \
    X(DOWNED, "DOWNED", "БЕЗ СОЗНАНИЯ") \
    X(DEAD, "DEAD", "ПОГИБ") \
    X(JURISDICTION, "JURISDICTION", "ЮРИСДИКЦИЯ") \
    X(ZONE, "ZONE", "ЗОНА") \
    X(ARMISTICE, "ARMISTICE", "ПЕРЕМИРИЕ") \
    X(NO_ARMISTICE, "OPEN", "ОБЫЧНАЯ") \
    X(BALANCE, "BALANCE", "БАЛАНС") \
    X(CRIMESTAT, "CRIMESTAT", "РОЗЫСК") \
    X(UNKNOWN, "UNKNOWN", "НЕИЗВЕСТНО") \
    X(STALE, "STALE", "УСТАРЕЛО") \
    X(U_MS, "m/s", "м/с") \
    X(U_KMS, "km/s", "км/с") \
    X(U_M, "m", "м") \
    X(U_KM, "km", "км") \
    X(U_BPM, "bpm", "уд/мин") \
    X(U_ATM, "atm", "атм") \
    X(NO_WIFI, "NO WI-FI", "НЕТ WI-FI") \
    X(GAME_OFFLINE, "GAME OFFLINE", "НЕТ СВЯЗИ С ИГРОЙ") \
    X(WRONG_PASSPHRASE, "WRONG PASSPHRASE", "НЕВЕРНЫЙ ПАРОЛЬ") \
    X(WAITING, "WAITING FOR PLAYER", "ОЖИДАНИЕ ИГРОКА") \
    X(NOT_AT_CONTROLS, "NOT AT CONTROLS", "НЕ ЗА ШТУРВАЛОМ") \
    X(D_WIFI, "Connecting to %s", "Подключение к %s") \
    X(D_RETRY, "Retry in %u s", "Повтор через %u с") \
    X(D_DIALLING, "Connecting...", "Подключение...") \
    X(D_PASSPHRASE, "Copy it from Options > Comms in the game", "Скопируйте его из Options > Comms в игре") \
    X(D_PRESS_RETRY, "Press any button to retry", "Нажмите любую кнопку для повтора") \
    X(D_WAITING, "Load into the game to see data", "Данные появятся после входа в игру") \
    X(D_SEAT, "Take a pilot seat to see ship status", "Сядьте в кресло пилота") \
    X(HINT_SETUP, "HOLD BOTH BUTTONS 3s FOR SETUP", "НАСТРОЙКА: ДЕРЖИТЕ ОБЕ КНОПКИ 3 с") \
    X(HINT_EXIT, "Hold both buttons 3s to exit", "Выход: держите обе кнопки 3 с") \
    X(HINT_LANG, "Press a button: Русский", "Нажмите кнопку: English") \
    X(OPENING_SETUP, "KEEP HOLDING", "ДЕРЖИТЕ") \
    X(SETUP, "Setup", "Настройка") \
    X(S_STEP1, "1. Join this Wi-Fi", "1. Подключитесь к Wi-Fi") \
    X(S_PASSWORD, "Password", "Пароль") \
    X(S_STEP2, "2. Open in browser", "2. Откройте в браузере") \
    X(S_SAVED, "SAVED", "СОХРАНЕНО") \
    X(W_INTRO, "Connect the companion to your Wi-Fi and to the game.", "Подключите компаньон к вашему Wi-Fi и к игре.") \
    X(W_LANG, "Language", "Язык") \
    X(W_SSID, "Wi-Fi name (2.4 GHz)", "Имя Wi-Fi (2,4 ГГц)") \
    X(W_WIFI_PASS, "Wi-Fi password", "Пароль Wi-Fi") \
    X(W_OPEN, "This network has no password", "Сеть без пароля") \
    X(W_HOST, "IP address of the game PC", "IP-адрес компьютера с игрой") \
    X(W_PORT, "Port", "Порт") \
    X(W_PASSPHRASE, "Telemetry passphrase", "Пароль телеметрии") \
    X(W_PASSPHRASE_HELP, "In the game: Options > Comms, FOIP, VR & Head Tracking. Allow Local Services Access from other computers there too.", "В игре: Options > Comms, FOIP, VR & Head Tracking. Там же разрешите Local Services Access для других компьютеров.") \
    X(W_KEPT, "Saved. Leave empty to keep it", "Сохранён. Оставьте пустым, чтобы не менять") \
    X(W_NOTICE, "The passphrase and telemetry cross your network unencrypted. Use a network you trust.", "Пароль и телеметрия идут по сети без шифрования. Используйте сеть, которой доверяете.") \
    X(W_SAVE, "Save", "Сохранить") \
    X(W_BACK, "Back", "Назад") \
    X(W_DONE, "Saved. The companion is restarting, you can close this page.", "Сохранено. Компаньон перезапускается, страницу можно закрыть.") \
    X(W_UNOFFICIAL, "Unofficial fan project, not endorsed or supported by RSI or Cloud Imperium Games. Telemetry stays on this device.", "Неофициальный фанатский проект, не одобрен и не поддерживается RSI и Cloud Imperium Games. Телеметрия остаётся на устройстве.") \
    X(E_SSID, "Enter the Wi-Fi name, up to 32 bytes.", "Введите имя Wi-Fi, не длиннее 32 байт.") \
    X(E_WIFI_PASS, "The Wi-Fi password must have 8 to 63 characters.", "В пароле Wi-Fi должно быть от 8 до 63 символов.") \
    X(E_HOST, "Enter the address of the game PC, for example 192.168.1.20.", "Введите адрес компьютера с игрой, например 192.168.1.20.") \
    X(E_PORT, "The port must be a number from 1 to 65535.", "Порт должен быть числом от 1 до 65535.") \
    X(E_PASSPHRASE, "The passphrase may have up to 128 Latin letters, digits and signs.", "Пароль телеметрии: до 128 латинских букв, цифр и знаков.")

typedef enum {
#define X(id, en, ru) TX_##id,
    SC_TEXTS(X)
#undef X
    TX_COUNT
} sc_text_t;

const char *sc_text(sc_lang_t lang, sc_text_t id);
