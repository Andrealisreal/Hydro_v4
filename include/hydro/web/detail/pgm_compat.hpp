#pragma once

#if defined(ARDUINO)
#include <pgmspace.h>

/// @brief Размещение строкового литерала интерфейса во Flash (AGENTS.md §3).
#define HYDRO_PROGMEM PROGMEM
#else
// На host-сборке Flash нет: атрибут не нужен, а <pgmspace.h> отсутствует.
#define HYDRO_PROGMEM
#endif
