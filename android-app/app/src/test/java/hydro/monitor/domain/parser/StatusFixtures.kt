package hydro.monitor.domain.parser

/**
 * Real-world payload from docs/API.md (`GET /api/status` sample) with the MQTT
 * envelope field `schema_version: 1` already present. Used by parser tests to
 * assert that the typed model mirrors the wire contract exactly.
 */
object StatusFixtures {

    val fullStatusJson: String = """
        {
          "schema_version": 1,
          "firmware": "0.1.1",
          "firmware_version": "0.1.1",
          "web_version": "0.2.0",
          "uptime_ms": 136652,
          "reset_reason": 1,
          "heap": { "free": 144584, "min_free": 128620 },
          "time": { "reliable": false, "status": "read_failed",
                    "local": "0000-00-00T00:00:00", "utc_offset_minutes": 240,
                    "suspect": false, "network_fallback": false, "grace_remaining_ms": 0,
                    "rtc": "2026-11-21T02:05:13", "rtc_valid": true,
                    "net": "2026-11-21T02:05:09", "delta_s": -4, "current_delta_s": 0,
                    "syncs": 2, "rtc_fail": 0 },
          "temperature": { "status": "disconnected", "c10": 0, "updates": 0, "suspect": false,
                           "grace_remaining_ms": 0, "bus": "no_presence", "devices": 0,
                           "line_state": "pulled_up", "pin": 25, "reset_tries": 3,
                           "reset_hits": 0, "search_fails": 0, "recovery_attempts": 0,
                           "recovery_successes": 0, "line_wiring": "external_pull_up",
                           "direct_reads": 0, "direct_hits": 0, "scratchpad": "000000000000000000",
                           "parasite": false },
          "climate": { "status": "ok", "present": true, "address": 56, "sda": 21, "scl": 22,
                       "temperature_c10": 247, "humidity_centi_percent": 5834,
                       "suspect": false, "grace_remaining_ms": 0, "reads": 12,
                       "updates": 11, "failures": 1 },
          "i2c": { "mask": 0, "critical": true, "polls": 28,
                   "devices": { "light": false, "heater_pump": false,
                                "fan_pump": false, "rtc": false } },
          "loads": { "light": false, "heater": false, "fans": false,
                     "pump_pwm": 0, "compressor": true },
          "automation": { "stage": 1, "day": 0, "calendar_used": false,
                          "window_open": false, "night": false, "pump_phase": "idle", "pump_held": false,
                          "pump_starts_total": 0, "pump_starts_window": 0,
                          "pump_starts_today": 0, "pump_remaining_ms": 0,
                          "pump_elapsed_ms": 0, "pump_phase_total_ms": 0,
                          "pump_run_seconds": 0, "pump_pause_minutes": 0,
                          "pump_last_pause_ms": 0, "pump_last_run_ms": 0,
                          "heater_on_elapsed_ms": 0, "heater_on_total_ms": 0,
                          "heater_on_count": 0, "heater_pause_remaining_ms": 0,
                          "heater_min_pause_s": 0, "fan_phase_remaining_ms": 0,
                          "fan_phase_elapsed_ms": 0, "fan_phase_total_ms": 0,
                          "fan_on_seconds": 0, "fan_off_seconds": 0, "fan_mode": "off",
                          "hold_remaining_ms": 0 },
          "safety": { "low_level_latched": false, "overflow": false,
                      "pump_allowed": true, "heater_allowed": false,
                      "watering_allowed": false, "loads_safe_required": true },
          "service": { "active": false, "remaining_ms": 0, "pending_commands": 0,
                       "commands_total": 0, "refused_total": 0,
                       "manual_watering_allowed": false, "manual_watering_reason": "" },
          "floats": { "min_raw_high": true, "max_raw_high": true,
                      "min_triggered": false, "max_triggered": false,
                      "min_active_high": false, "max_active_high": false,
                      "min_wiring": "internal_pull_up", "max_wiring": "internal_pull_up" },
          "net": { "connected": true, "state": "connected", "ip": "192.168.31.180",
                   "ssid": "Redmi_62C3", "rssi": -58, "attempt": 0, "connects": 1,
                   "disconnects": 0, "last_outage_ms": 0, "longest_outage_ms": 0 },
          "log": { "accepted": 9, "dropped": 0, "suppressed": 0 },
          "web": { "requests": 0, "truncated": 0, "last_client": "" },
          "led": { "on": false },
          "mqtt": { "state": "disabled", "enabled": false, "has_password": false,
                    "port": 8883, "reconnects": 0, "publish_failures": 0,
                    "last_publish_ms": 0, "host": "", "username": "",
                    "device_id": "hydro", "root_topic": "hydro" }
        }
    """.trimIndent()
}
