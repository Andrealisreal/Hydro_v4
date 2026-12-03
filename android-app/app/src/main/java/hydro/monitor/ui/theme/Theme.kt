package hydro.monitor.ui.theme

import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Surface
import androidx.compose.material3.darkColorScheme
import androidx.compose.material3.dynamicDarkColorScheme
import androidx.compose.material3.dynamicLightColorScheme
import androidx.compose.material3.lightColorScheme
import androidx.compose.runtime.Composable
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.Modifier
import androidx.compose.ui.platform.LocalContext

private val LightColors = lightColorScheme(
    primary = HydroBlue,
    secondary = HydroGreen,
    tertiary = HydroTeal,
    background = Color(0xFFF3F8FB),
    onBackground = Color(0xFF10202B),
    surface = Color(0xFFF9FCFF),
    onSurface = Color(0xFF10202B),
    surfaceVariant = Color(0xFFDCEAF2),
    onSurfaceVariant = Color(0xFF405563),
    error = Color(0xFFBA1A1A),
    onError = Color.White,
    errorContainer = Color(0xFFFFDAD6),
    onErrorContainer = Color(0xFF410002),
)

private val DarkColors = darkColorScheme(
    primary = HydroBlueLight,
    secondary = HydroGreenLight,
    tertiary = HydroTealLight,
    background = HydroBackground,
    onBackground = HydroOnSurface,
    surface = HydroSurface,
    onSurface = HydroOnSurface,
    surfaceVariant = HydroSurfaceVariant,
    onSurfaceVariant = HydroOnSurfaceVariant,
    outline = Color(0xFF6F8999),
    error = HydroError,
    onError = Color(0xFF5A1015),
    errorContainer = HydroErrorContainer,
    onErrorContainer = HydroOnErrorContainer,
)

@Composable
fun HydroMonitorTheme(
    darkTheme: Boolean = true,
    dynamicColor: Boolean = false,
    content: @Composable () -> Unit,
) {
    val colorScheme = when {
        dynamicColor -> {
            val context = LocalContext.current
            if (darkTheme) dynamicDarkColorScheme(context) else dynamicLightColorScheme(context)
        }
        darkTheme -> DarkColors
        else -> LightColors
    }
    MaterialTheme(colorScheme = colorScheme, typography = Typography) {
        Surface(
            modifier = Modifier,
            color = Color.Transparent,
            contentColor = colorScheme.onBackground,
            content = content,
        )
    }
}
