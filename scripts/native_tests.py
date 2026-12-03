"""Сборка host-тестов для среды native.

Тесты лежат в test/unit и не смешиваются с production-кодом.
Код прошивки в host-сборку не попадает: он вызывает Arduino, WiFi и FreeRTOS.

Файл подключён как `extra_scripts = pre:scripts/native_tests.py` в [env:native].
"""

import os

Import("env")

project_dir = env.subst("$PROJECT_DIR")

# Пути включения задаются явно: источники, добавленные через BuildSources,
# не наследуют -I из build_flags.
env.Append(
    CPPPATH=[
        os.path.join(project_dir, "include"),
        os.path.join(project_dir, "test", "unit"),
    ]
)

env.BuildSources(
    "$BUILD_DIR/test_unit",
    "$PROJECT_DIR/test/unit",
    src_filter="+<*>",
)

# Чистая логика, которая проверяется host-тестами. Список явный: код,
# зависящий от Arduino и FreeRTOS, в host-сборку попадать не должен.
env.BuildSources(
    "$BUILD_DIR/domain",
    "$PROJECT_DIR/src/domain",
    src_filter=[
        "+<settings/*.cpp>",
        "+<mqtt/mqtt_settings.cpp>",
        "+<mqtt/mqtt_manager.cpp>",
        "+<time/*.cpp>",
        "+<sensors/*.cpp>",
        "+<relays/*.cpp>",
        "+<safety/*.cpp>",
        "+<pump/*.cpp>",
        "+<light/*.cpp>",
        "+<heater/*.cpp>",
        "+<fan/*.cpp>",
        "+<stage/*.cpp>",
        "+<automation/*.cpp>",
        "+<service/*.cpp>",
        "+<diag/*.cpp>",
        "+<update/*.cpp>",
    ],
)

# Сетевая логика без Arduino: только расчёт, без WiFi и сокетов.
env.BuildSources(
    "$BUILD_DIR/net",
    "$PROJECT_DIR/src/net",
    src_filter=["+<link_stats.cpp>", "+<wifi_settings.cpp>"],
)

# Журнал: коды событий, запись, кольцо и менеджер. Приёмники (Serial, Telnet)
# живут в адаптерах и в host-сборку не попадают.
env.BuildSources(
    "$BUILD_DIR/log",
    "$PROJECT_DIR/src/log",
    src_filter=[
        "+<log_codes.cpp>",
        "+<log_record.cpp>",
        "+<log_ring.cpp>",
        "+<log_manager.cpp>",
        "+<log_file_sink.cpp>",
    ],
)

# Веб: снимок состояния, JSON и страницы монитора/диагностики. Транспорт (WebServer,
# задача FreeRTOS) зависит от Arduino и в host-сборку не попадает.
env.BuildSources(
    "$BUILD_DIR/web",
    "$PROJECT_DIR/src/web",
    src_filter=[
        "+<status_store.cpp>",
        "+<status_json.cpp>",
        "+<monitor_page.cpp>",
        "+<diagnostics_page.cpp>",
        "+<page_assets.cpp>",
        "+<settings_mailbox.cpp>",
        "+<settings_form.cpp>",
        "+<settings_page.cpp>",
        "+<water_quality_form.cpp>",
        "+<water_quality_mailbox.cpp>",
        "+<wifi_form.cpp>",
        "+<wifi_mailbox.cpp>",
        "+<wifi_page.cpp>",
        "+<mqtt_form.cpp>",
        "+<mqtt_page.cpp>",
        "+<mqtt_mailbox.cpp>",
        "+<service_mailbox.cpp>",
        "+<service_form.cpp>",
        "+<service_page.cpp>",
        "+<log_page.cpp>",
    ],
)