package hydro.monitor.ui.screens

import androidx.compose.foundation.Canvas
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.verticalScroll
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Slider
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.collectAsState
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Modifier
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.Path
import androidx.compose.ui.graphics.drawscope.Stroke
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.dp
import hydro.monitor.HydroMonitorViewModel
import hydro.monitor.R
import hydro.monitor.domain.model.TelemetrySample
import hydro.monitor.domain.telemetry.MAX_CHART_HOURS
import hydro.monitor.domain.telemetry.MIN_CHART_HOURS
import hydro.monitor.domain.telemetry.ChartScale
import hydro.monitor.domain.telemetry.TelemetryMetric
import hydro.monitor.domain.telemetry.TelemetryPoint
import hydro.monitor.domain.telemetry.TelemetryWindow
import hydro.monitor.domain.telemetry.chartScale
import hydro.monitor.domain.telemetry.pointsFor
import hydro.monitor.domain.telemetry.telemetryWindow
import hydro.monitor.domain.telemetry.visibleTelemetrySamples
import hydro.monitor.ui.components.GlassCard
import hydro.monitor.ui.theme.HydroBlue
import hydro.monitor.ui.theme.HydroGreen
import hydro.monitor.ui.theme.HydroTeal
import java.text.SimpleDateFormat
import java.util.Date
import java.util.Locale

/** Local-only telemetry charts retained by the Android application. */
@Composable
fun ChartsScreen(viewModel: HydroMonitorViewModel) {
    val state by viewModel.state.collectAsState()
    var hours by remember { mutableIntStateOf(MAX_CHART_HOURS) }
    val window = remember(state.telemetry, hours) {
        telemetryWindow(state.telemetry, hours)
    }
    val visibleSamples = remember(state.telemetry, hours) {
        visibleTelemetrySamples(state.telemetry, hours)
    }

    Column(
        modifier = Modifier
            .fillMaxSize()
            .padding(16.dp),
        verticalArrangement = Arrangement.spacedBy(12.dp),
    ) {
        Text(stringResource(R.string.screen_charts), style = MaterialTheme.typography.headlineSmall)
        Text(
            stringResource(R.string.charts_subtitle),
            color = MaterialTheme.colorScheme.onSurfaceVariant,
            style = MaterialTheme.typography.bodyMedium,
        )
        ChartRangeSelector(hours) { hours = it }

        Column(
            modifier = Modifier
                .fillMaxWidth()
                .weight(1f)
                .verticalScroll(rememberScrollState()),
            verticalArrangement = Arrangement.spacedBy(12.dp),
        ) {
            if (visibleSamples.isEmpty()) {
                GlassCard {
                    Text(stringResource(R.string.charts_no_data), style = MaterialTheme.typography.titleMedium)
                    Text(
                        stringResource(R.string.charts_waiting),
                        color = MaterialTheme.colorScheme.onSurfaceVariant,
                        modifier = Modifier.padding(top = 6.dp),
                    )
                }
            } else {
                TelemetryChart(
                    title = stringResource(R.string.chart_liquid_temperature),
                    unit = stringResource(R.string.chart_temperature_unit),
                    metric = TelemetryMetric.LIQUID_TEMPERATURE,
                    samples = visibleSamples,
                    window = window,
                    hours = hours,
                    color = HydroBlue,
                )
                TelemetryChart(
                    title = stringResource(R.string.chart_air_temperature),
                    unit = stringResource(R.string.chart_temperature_unit),
                    metric = TelemetryMetric.AIR_TEMPERATURE,
                    samples = visibleSamples,
                    window = window,
                    hours = hours,
                    color = HydroGreen,
                )
                TelemetryChart(
                    title = stringResource(R.string.chart_humidity),
                    unit = stringResource(R.string.chart_humidity_unit),
                    metric = TelemetryMetric.HUMIDITY,
                    samples = visibleSamples,
                    window = window,
                    hours = hours,
                    color = HydroTeal,
                )
                TelemetryChart(
                    title = stringResource(R.string.chart_ph),
                    unit = stringResource(R.string.chart_ph_unit),
                    metric = TelemetryMetric.PH,
                    samples = visibleSamples,
                    window = window,
                    hours = hours,
                    color = HydroBlue,
                )
                TelemetryChart(
                    title = stringResource(R.string.chart_tds_ppm),
                    unit = stringResource(R.string.chart_ppm_unit),
                    metric = TelemetryMetric.TDS_PPM,
                    samples = visibleSamples,
                    window = window,
                    hours = hours,
                    color = HydroTeal,
                )
            }
        }
    }
}

/** Fixed range control kept outside the chart scroll container so it stays visible. */
@Composable
internal fun ChartRangeSelector(hours: Int, onHoursChanged: (Int) -> Unit) {
    GlassCard {
        Text(
            stringResource(R.string.charts_range, hours),
            style = MaterialTheme.typography.titleMedium,
            fontWeight = FontWeight.SemiBold,
        )
        Slider(
            value = hours.toFloat(),
            onValueChange = { onHoursChanged(it.toInt().coerceIn(MIN_CHART_HOURS, MAX_CHART_HOURS)) },
            valueRange = MIN_CHART_HOURS.toFloat()..MAX_CHART_HOURS.toFloat(),
            steps = MAX_CHART_HOURS - MIN_CHART_HOURS - 1,
            modifier = Modifier.fillMaxWidth(),
        )
        Row(modifier = Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.SpaceBetween) {
            Text(stringResource(R.string.charts_range_min), style = MaterialTheme.typography.labelSmall)
            Text(stringResource(R.string.charts_range_max), style = MaterialTheme.typography.labelSmall)
        }
    }
}

@Composable
private fun TelemetryChart(
    title: String,
    unit: String,
    metric: TelemetryMetric,
    samples: List<TelemetrySample>,
    window: TelemetryWindow?,
    hours: Int,
    color: Color,
) {
    val points = remember(samples, metric) { samples.pointsFor(metric) }
    val scale = remember(points, metric) { chartScale(points, metric) }
    GlassCard {
        Text(title, style = MaterialTheme.typography.titleMedium, color = color, fontWeight = FontWeight.SemiBold)
        if (points.isEmpty() || window == null || scale == null) {
            Text(stringResource(R.string.chart_no_metric_data), modifier = Modifier.padding(top = 8.dp))
        } else {
            Column(modifier = Modifier.fillMaxWidth().padding(top = 8.dp)) {
                Row(modifier = Modifier.fillMaxWidth(), verticalAlignment = androidx.compose.ui.Alignment.CenterVertically) {
                    ChartScaleLabels(scale = scale, unit = unit)
                    ChartCanvas(
                        points = points,
                        window = window,
                        scale = scale,
                        color = color,
                        modifier = Modifier.weight(1f).height(210.dp),
                    )
                }
                Row(modifier = Modifier.fillMaxWidth()) {
                    Spacer(modifier = Modifier.width(52.dp))
                    TimeAxisLabels(window = window, hours = hours, modifier = Modifier.weight(1f))
                }
            }
            Row(
                modifier = Modifier.fillMaxWidth().padding(top = 6.dp),
                horizontalArrangement = Arrangement.SpaceBetween,
            ) {
                Text(
                    "${points.minOf { it.value }.formatChartValue()}–${points.maxOf { it.value }.formatChartValue()} $unit",
                    style = MaterialTheme.typography.labelSmall,
                )
                Text(stringResource(R.string.charts_points, points.size), style = MaterialTheme.typography.labelSmall)
            }
        }
    }
}

@Composable
private fun ChartScaleLabels(scale: ChartScale, unit: String) {
    Column(
        modifier = Modifier.width(52.dp).height(210.dp),
        verticalArrangement = Arrangement.SpaceBetween,
        horizontalAlignment = androidx.compose.ui.Alignment.End,
    ) {
        scale.labels.asReversed().forEach { label ->
            Text(
                text = "${label.formatChartValue()} $unit",
                style = MaterialTheme.typography.labelSmall,
                maxLines = 1,
            )
        }
    }
}

@Composable
private fun TimeAxisLabels(window: TelemetryWindow, hours: Int, modifier: Modifier) {
    val formatter = remember(hours) {
        SimpleDateFormat(if (hours <= 24) "HH:mm" else "dd.MM HH:mm", Locale.getDefault())
    }
    Row(modifier = modifier, horizontalArrangement = Arrangement.SpaceBetween) {
        listOf(window.startMs, window.startMs + (window.endMs - window.startMs) / 2L, window.endMs).forEach { timestamp ->
            Text(formatter.format(Date(timestamp)), style = MaterialTheme.typography.labelSmall)
        }
    }
}

@Composable
private fun ChartCanvas(
    points: List<TelemetryPoint>,
    window: TelemetryWindow,
    scale: ChartScale,
    color: Color,
    modifier: Modifier,
) {
    Canvas(modifier) {
        val left = 4.dp.toPx()
        val right = size.width - 4.dp.toPx()
        val top = 8.dp.toPx()
        val bottom = size.height - 8.dp.toPx()
        val timeRange = (window.endMs - window.startMs).coerceAtLeast(1L)
        val valueRange = (scale.maximum - scale.minimum).coerceAtLeast(1.0)

        scale.labels.forEach { label ->
            val y = bottom - (bottom - top) * ((label - scale.minimum) / valueRange).toFloat()
            drawLine(
                color = color.copy(alpha = 0.18f),
                start = Offset(left, y),
                end = Offset(right, y),
                strokeWidth = 1.dp.toPx(),
            )
        }
        drawLine(color = color.copy(alpha = 0.65f), start = Offset(left, top), end = Offset(left, bottom), strokeWidth = 1.dp.toPx())
        drawLine(color = color.copy(alpha = 0.65f), start = Offset(left, bottom), end = Offset(right, bottom), strokeWidth = 1.dp.toPx())

        val path = Path()
        points.forEachIndexed { index, point ->
            val x = left + (right - left) * (point.timestampMs - window.startMs).toFloat() / timeRange
            val y = bottom - (bottom - top) * ((point.value - scale.minimum) / valueRange).toFloat()
            if (index == 0) {
                path.moveTo(x, y)
            } else {
                path.lineTo(x, y)
            }
        }
        drawPath(path, color = color, style = Stroke(width = 3.dp.toPx()))
    }
}

private fun Double.formatChartValue(): String = "%.1f".format(java.util.Locale.ROOT, this)