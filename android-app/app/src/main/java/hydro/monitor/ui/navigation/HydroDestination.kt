package hydro.monitor.ui.navigation

import androidx.annotation.StringRes
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.automirrored.filled.List
import androidx.compose.material.icons.filled.Home
import androidx.compose.material.icons.filled.Info
import androidx.compose.material.icons.filled.Settings
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.SolidColor
import androidx.compose.ui.graphics.vector.ImageVector
import androidx.compose.ui.graphics.vector.path
import androidx.compose.ui.unit.dp
import hydro.monitor.R

/** Main destinations. Settings contain separate connection and background entries. */
enum class HydroDestination(
    val route: String,
    @StringRes val labelRes: Int,
    val icon: ImageVector,
    val showInBottomBar: Boolean = true,
) {
    DASHBOARD("dashboard", R.string.screen_dashboard, Icons.Filled.Home),
    CHARTS("charts", R.string.screen_charts, ChartIcon),
    EVENTS("events", R.string.screen_events, Icons.AutoMirrored.Filled.List),
    SETTINGS("settings", R.string.screen_settings, Icons.Filled.Settings),
    ABOUT("about", R.string.screen_about, Icons.Filled.Info, false),
    CONNECTION("settings/connection", R.string.settings_connection_title, Icons.Filled.Settings, false),
    BACKGROUND("settings/background", R.string.settings_background_screen_title, Icons.Filled.Settings, false),
    EVENT_NOTIFICATIONS("settings/event-notifications", R.string.settings_event_notifications_title, Icons.Filled.Settings, false),
    UPDATES("settings/updates", R.string.settings_updates_title, Icons.Filled.Info, false),
}

private val ChartIcon: ImageVector
    get() = ImageVector.Builder(
        name = "HydroChart",
        defaultWidth = 24.dp,
        defaultHeight = 24.dp,
        viewportWidth = 24f,
        viewportHeight = 24f,
    ).apply {
        path(fill = SolidColor(Color.Black)) {
            moveTo(4f, 19f)
            lineTo(4f, 5f)
            lineTo(6f, 5f)
            lineTo(6f, 17f)
            lineTo(20f, 17f)
            lineTo(20f, 19f)
            close()
            moveTo(7f, 15f)
            lineTo(10.5f, 10.5f)
            lineTo(13f, 13f)
            lineTo(18f, 7f)
            lineTo(19.5f, 8.5f)
            lineTo(13f, 16f)
            lineTo(10.5f, 13.5f)
            lineTo(8.5f, 16f)
            close()
        }
    }.build()
