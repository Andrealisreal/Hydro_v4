package hydro.monitor.ui.screens

import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.ColumnScope
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.RowScope
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.verticalScroll
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.collectAsState
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableLongStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.unit.dp
import hydro.monitor.HydroMonitorViewModel
import hydro.monitor.R
import hydro.monitor.domain.model.Availability
import hydro.monitor.domain.model.ConnectionState
import hydro.monitor.domain.model.Freshness
import hydro.monitor.domain.model.HydroStatus
import hydro.monitor.domain.model.StatusFreshness
import hydro.monitor.domain.text.MonitorTextFormatter
import hydro.monitor.ui.components.GlassCard
import hydro.monitor.ui.messageRes
import kotlinx.coroutines.delay

/** Read-only dashboard that mirrors the operator sections of the ESP32 web monitor. */
@Composable
fun DashboardScreen(viewModel: HydroMonitorViewModel) {
    val state by viewModel.state.collectAsState()
    val status = state.status
    var nowMs by remember { mutableLongStateOf(System.currentTimeMillis()) }

    LaunchedEffect(state.statusReceivedAtMs) {
        while (true) {
            nowMs = System.currentTimeMillis()
            delay(1_000L)
        }
    }

    val ageMs = state.statusReceivedAtMs?.let { (nowMs - it).coerceAtLeast(0L) }
    val freshness = StatusFreshness.of(ageMs)
    Column(
        modifier = Modifier
            .fillMaxSize()
            .verticalScroll(rememberScrollState())
            .padding(16.dp),
        verticalArrangement = Arrangement.spacedBy(12.dp),
    ) {
        Text(stringResource(R.string.screen_dashboard), style = MaterialTheme.typography.headlineMedium)
        Text(
            text = stringResource(R.string.dashboard_subtitle),
            color = MaterialTheme.colorScheme.onSurfaceVariant,
            style = MaterialTheme.typography.bodyMedium,
        )

        AlarmBanner(status)

        Row(horizontalArrangement = Arrangement.spacedBy(12.dp)) {
            MetricCard(
                title = stringResource(R.string.dashboard_connection),
                value = stringResource(state.connectionState.messageRes()),
                accent = state.connectionState == ConnectionState.CONNECTED,
            )
            MetricCard(
                title = stringResource(R.string.dashboard_device),
                value = when (state.availability) {
                    Availability.ONLINE -> stringResource(R.string.availability_online)
                    Availability.OFFLINE -> stringResource(R.string.availability_offline)
                    Availability.UNKNOWN -> stringResource(R.string.availability_unknown)
                },
                accent = state.availability == Availability.ONLINE,
            )
        }

        Row(horizontalArrangement = Arrangement.spacedBy(12.dp)) {
            MetricCard(
                title = stringResource(R.string.dashboard_freshness_title),
                value = stringResource(freshness.messageRes()),
                accent = freshness == Freshness.FRESH,
            )
            MetricCard(
                title = stringResource(R.string.dashboard_starts_title),
                value = MonitorTextFormatter.pumpStartsToday(status?.automation),
                accent = true,
            )
        }

        if (status == null) {
            GlassCard {
                Text(stringResource(R.string.dashboard_no_status), style = MaterialTheme.typography.titleMedium)
                Text(
                    stringResource(R.string.dashboard_waiting),
                    color = MaterialTheme.colorScheme.onSurfaceVariant,
                    modifier = Modifier.padding(top = 6.dp),
                )
            }
        } else {
            ControllerSection(status)
            TimeSection(status)
            AutomationSection(status)
            SensorsSection(status)
            ClimateSection(status)
            I2cSection(status)
            LoadsSection(status)
            SafetySection(status)
        }
    }
}

@Composable
private fun AlarmBanner(status: HydroStatus?) {
    val messages = buildList {
        if (status?.safety?.lowLevelLatched == true) add(stringResource(R.string.dashboard_alarm_low_banner))
        if (status?.i2c?.critical == true) add(stringResource(R.string.dashboard_alarm_i2c_banner))
        if (status?.safety?.overflow == true) add(stringResource(R.string.dashboard_alarm_overflow_banner))
        if (status?.time?.reliable == false) add(stringResource(R.string.dashboard_alarm_time_banner))
    }
    if (messages.isEmpty()) return

    GlassCard(
        modifier = Modifier.fillMaxWidth(),
        containerColor = MaterialTheme.colorScheme.errorContainer,
        contentColor = MaterialTheme.colorScheme.onErrorContainer,
        borderColor = MaterialTheme.colorScheme.error.copy(alpha = 0.55f),
    ) {
        messages.forEach { message ->
            Text(
                text = message,
                color = MaterialTheme.colorScheme.onErrorContainer,
                fontWeight = FontWeight.SemiBold,
                style = MaterialTheme.typography.bodyMedium,
            )
        }
    }
}

@Composable
private fun ControllerSection(status: HydroStatus) {
    StatusSection(stringResource(R.string.dashboard_controller_title)) {
        StatusRow(
            stringResource(R.string.dashboard_firmware),
            status.firmwareVersion ?: status.firmware ?: "—",
        )
        StatusRow(stringResource(R.string.dashboard_web_version), status.webVersion ?: "—")
        StatusRow(stringResource(R.string.dashboard_ip), status.net?.ip ?: "—")
        StatusRow(stringResource(R.string.dashboard_uptime), MonitorTextFormatter.duration(status.uptimeMs))
        StatusRow(stringResource(R.string.dashboard_mqtt_device), status.mqtt?.deviceId ?: "—")
    }
}

@Composable
private fun TimeSection(status: HydroStatus) {
    val time = status.time
    StatusSection(stringResource(R.string.dashboard_time_title)) {
        StatusRow(stringResource(R.string.dashboard_current_time), MonitorTextFormatter.time(time))
        StatusRow(
            stringResource(R.string.dashboard_time_state),
            MonitorTextFormatter.timeStatus(time),
            alarm = time?.reliable != true || time.suspect == true,
        )
        if (time?.networkFallback == true || time?.suspect == true) {
            StatusRow(
                stringResource(R.string.dashboard_time_grace),
                MonitorTextFormatter.duration(time.graceRemainingMs),
                alarm = true,
            )
        }
    }
}

@Composable
private fun AutomationSection(status: HydroStatus) {
    val automation = status.automation
    StatusSection(stringResource(R.string.dashboard_automation_title)) {
        StatusRow(stringResource(R.string.dashboard_stage), MonitorTextFormatter.stage(automation))
        StatusRow(stringResource(R.string.dashboard_stage_mode), MonitorTextFormatter.stageMode(automation))
        StatusRow(stringResource(R.string.dashboard_water_window), MonitorTextFormatter.window(automation))
        StatusRow(stringResource(R.string.dashboard_pump_phase), MonitorTextFormatter.pumpPhase(automation?.pumpPhase))
        StatusRow(
            stringResource(R.string.dashboard_pump_hold),
            MonitorTextFormatter.hold(automation),
            alarm = automation?.pumpHeld == true,
        )
        StatusRow(stringResource(R.string.dashboard_phase_elapsed), MonitorTextFormatter.duration(automation?.pumpElapsedMs))
        StatusRow(stringResource(R.string.dashboard_phase_remaining), MonitorTextFormatter.duration(automation?.pumpRemainingMs))
        StatusRow(stringResource(R.string.dashboard_pump_cycle), MonitorTextFormatter.cycle(automation))
        StatusRow(
            stringResource(R.string.dashboard_pump_starts),
            stringResource(
                R.string.dashboard_pump_starts_value,
                automation?.pumpStartsToday ?: 0L,
                automation?.pumpStartsWindow ?: 0L,
                automation?.pumpStartsTotal ?: 0L,
            ),
        )
    }
}

@Composable
private fun SensorsSection(status: HydroStatus) {
    val temperature = status.temperature
    val floats = status.floats
    StatusSection(stringResource(R.string.dashboard_sensors_title)) {
        StatusRow(
            stringResource(R.string.dashboard_temperature_title),
            MonitorTextFormatter.temperature(temperature),
            alarm = temperature?.status != "ok",
        )
        StatusRow(
            stringResource(R.string.dashboard_temperature_warning),
            MonitorTextFormatter.temperatureWarning(temperature),
            alarm = temperature?.suspect == true,
        )
        StatusRow(
            stringResource(R.string.dashboard_ph),
            status.waterQuality?.ph?.value?.let { "%.3f pH".format(java.util.Locale.ROOT, it) }
                ?: "нет данных",
            alarm = status.waterQuality?.ph?.status != "ok",
        )
        StatusRow(
            stringResource(R.string.dashboard_tds_ppm),
            status.waterQuality?.tds?.takeIf { it.status == "ok" }?.ppm?.let { "$it ppm" }
                ?: "нет данных",
            alarm = status.waterQuality?.tds?.status != "ok",
        )
        StatusRow(
            stringResource(R.string.dashboard_low_level),
            MonitorTextFormatter.triggered(floats?.minTriggered),
            alarm = floats?.minTriggered == true,
        )
        StatusRow(
            stringResource(R.string.dashboard_high_level),
            MonitorTextFormatter.triggered(floats?.maxTriggered),
            alarm = floats?.maxTriggered == true,
        )
    }
}

@Composable
private fun ClimateSection(status: HydroStatus) {
    val climate = status.climate
    StatusSection(stringResource(R.string.dashboard_climate_title)) {
        StatusRow(
            stringResource(R.string.dashboard_climate_temperature),
            MonitorTextFormatter.climateTemperature(climate),
            alarm = climate?.status != "ok",
        )
        StatusRow(
            stringResource(R.string.dashboard_climate_humidity),
            MonitorTextFormatter.climateHumidity(climate),
            alarm = climate?.status != "ok",
        )
        StatusRow(
            stringResource(R.string.dashboard_climate_temperature_state),
            MonitorTextFormatter.climateTemperatureState(climate, status.settings),
            alarm = MonitorTextFormatter.climateTemperatureState(climate, status.settings) in setOf("холодно", "жарко"),
        )
        StatusRow(
            stringResource(R.string.dashboard_climate_humidity_state),
            MonitorTextFormatter.climateHumidityState(climate, status.settings),
            alarm = MonitorTextFormatter.climateHumidityState(climate, status.settings) in setOf("сухо", "влажно"),
        )
        StatusRow(
            stringResource(R.string.dashboard_climate_warning),
            MonitorTextFormatter.climateWarning(climate),
            alarm = climate?.suspect == true,
        )
    }
}

@Composable
private fun LoadsSection(status: HydroStatus) {
    val loads = status.loads
    val automation = status.automation
    val devices = status.i2c?.devices
    StatusSection(stringResource(R.string.dashboard_loads_title)) {
        StatusRow(stringResource(R.string.dashboard_light), MonitorTextFormatter.load(devices?.light, loads?.light))
        StatusRow(stringResource(R.string.dashboard_heater), MonitorTextFormatter.load(devices?.heaterPump, loads?.heater))
        StatusRow(stringResource(R.string.dashboard_fans), MonitorTextFormatter.load(devices?.fanPump, loads?.fans))
        StatusRow(
            stringResource(R.string.dashboard_pump),
            if (devices?.fanPump == true) MonitorTextFormatter.pwm(loads?.pumpPwm) else "неизвестно",
        )
        StatusRow(stringResource(R.string.dashboard_compressor), MonitorTextFormatter.load(devices?.heaterPump, loads?.compressor))
        StatusRow(stringResource(R.string.dashboard_heater_working), MonitorTextFormatter.duration(automation?.heaterOnElapsedMs))
        StatusRow(stringResource(R.string.dashboard_heater_pause), MonitorTextFormatter.duration(automation?.heaterPauseRemainingMs))
        StatusRow(stringResource(R.string.dashboard_fan_phase), fanPhaseValue(automation, loads?.fans))
    }
}

@Composable
private fun I2cSection(status: HydroStatus) {
    val devices = status.i2c?.devices
    StatusSection(stringResource(R.string.dashboard_i2c_title)) {
        StatusRow(
            stringResource(R.string.dashboard_i2c_aht10),
            MonitorTextFormatter.i2cDevice(status.climate?.present),
            alarm = status.climate?.present == false,
        )
        StatusRow(
            stringResource(R.string.dashboard_i2c_light),
            MonitorTextFormatter.i2cDevice(devices?.light),
            alarm = devices?.light == false,
        )
        StatusRow(
            stringResource(R.string.dashboard_i2c_heater),
            MonitorTextFormatter.i2cDevice(devices?.heaterPump),
            alarm = devices?.heaterPump == false,
        )
        StatusRow(
            stringResource(R.string.dashboard_i2c_fan),
            MonitorTextFormatter.i2cDevice(devices?.fanPump),
            alarm = devices?.fanPump == false,
        )
        StatusRow(
            stringResource(R.string.dashboard_i2c_rtc),
            MonitorTextFormatter.i2cDevice(devices?.rtc),
            alarm = devices?.rtc == false,
        )
        StatusRow(
            stringResource(R.string.dashboard_i2c_ph),
            MonitorTextFormatter.i2cDevice(devices?.ph ?: status.waterQuality?.ph?.present),
            alarm = devices?.ph == false || status.waterQuality?.ph?.present == false,
        )
        StatusRow(
            stringResource(R.string.dashboard_i2c_tds),
            MonitorTextFormatter.i2cDevice(devices?.tds ?: status.waterQuality?.tds?.present),
            alarm = devices?.tds == false || status.waterQuality?.tds?.present == false,
        )
    }
}

private fun fanPhaseValue(automation: hydro.monitor.domain.model.AutomationInfo?, fansOn: Boolean?): String = when {
    automation == null -> "нет данных"
    automation.fanMode == "off" -> "выключены"
    automation.fanMode == "always" -> "постоянно"
    automation.fanPhaseTotalMs == 0L -> "нет фазы"
    else -> "${if (fansOn == true) "работа" else "пауза"} · ${MonitorTextFormatter.duration(automation.fanPhaseRemainingMs)}"
}

@Composable
private fun SafetySection(status: HydroStatus) {
    val safety = status.safety
    StatusSection(stringResource(R.string.dashboard_safety_title)) {
        StatusRow(
            stringResource(R.string.dashboard_low_level_alarm),
            if (safety?.lowLevelLatched == true) stringResource(R.string.dashboard_latched) else stringResource(R.string.dashboard_no),
            alarm = safety?.lowLevelLatched == true,
        )
        StatusRow(
            stringResource(R.string.dashboard_overflow),
            if (safety?.overflow == true) stringResource(R.string.dashboard_yes) else stringResource(R.string.dashboard_no),
            alarm = safety?.overflow == true,
        )
        StatusRow(stringResource(R.string.dashboard_pump_allowed), MonitorTextFormatter.yesNo(safety?.pumpAllowed), alarm = safety?.pumpAllowed == false)
        StatusRow(stringResource(R.string.dashboard_heater_allowed), MonitorTextFormatter.yesNo(safety?.heaterAllowed), alarm = safety?.heaterAllowed == false)
        StatusRow(
            stringResource(R.string.dashboard_watering),
            when (safety?.wateringAllowed) {
                true -> stringResource(R.string.dashboard_allowed)
                false -> stringResource(R.string.dashboard_blocked)
                null -> "нет данных"
            },
            alarm = safety?.wateringAllowed == false,
        )
        StatusRow(
            stringResource(R.string.dashboard_safe_loads),
            if (safety?.loadsSafeRequired == true) stringResource(R.string.dashboard_safe_loads_active) else stringResource(R.string.dashboard_safe_loads_normal),
            alarm = safety?.loadsSafeRequired == true,
        )
        Text(
            stringResource(R.string.dashboard_safe_loads_explanation),
            color = MaterialTheme.colorScheme.onSurfaceVariant,
            style = MaterialTheme.typography.bodySmall,
            modifier = Modifier.padding(top = 4.dp),
        )
    }
}

@Composable
private fun StatusSection(title: String, content: @Composable ColumnScope.() -> Unit) {
    GlassCard {
        Text(title, style = MaterialTheme.typography.titleMedium, color = MaterialTheme.colorScheme.primary, fontWeight = FontWeight.SemiBold)
        Column(modifier = Modifier.padding(top = 6.dp), verticalArrangement = Arrangement.spacedBy(2.dp), content = content)
    }
}

@Composable
private fun RowScope.MetricCard(title: String, value: String, accent: Boolean) {
    GlassCard(modifier = Modifier.weight(1f)) {
        Text(title, style = MaterialTheme.typography.labelMedium, color = MaterialTheme.colorScheme.onSurfaceVariant)
        Text(
            value,
            style = MaterialTheme.typography.titleMedium,
            color = if (accent) MaterialTheme.colorScheme.primary else MaterialTheme.colorScheme.onSurface,
            fontWeight = FontWeight.SemiBold,
            modifier = Modifier.padding(top = 6.dp),
        )
    }
}

@Composable
private fun StatusRow(label: String, value: String, alarm: Boolean = false) {
    Row(
        modifier = Modifier.fillMaxWidth().padding(vertical = 5.dp),
        horizontalArrangement = Arrangement.spacedBy(12.dp),
        verticalAlignment = Alignment.CenterVertically,
    ) {
        Text(label, modifier = Modifier.weight(1f), color = MaterialTheme.colorScheme.onSurfaceVariant, style = MaterialTheme.typography.bodyMedium)
        Text(
            value,
            modifier = Modifier.weight(1f),
            color = if (alarm) MaterialTheme.colorScheme.error else MaterialTheme.colorScheme.onSurface,
            fontWeight = if (alarm) FontWeight.Bold else FontWeight.Medium,
            textAlign = TextAlign.End,
            maxLines = 2,
            overflow = TextOverflow.Ellipsis,
            style = MaterialTheme.typography.bodyMedium,
        )
    }
}