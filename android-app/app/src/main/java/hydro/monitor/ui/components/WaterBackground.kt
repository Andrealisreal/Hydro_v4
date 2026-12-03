package hydro.monitor.ui.components

import androidx.compose.animation.core.RepeatMode
import androidx.compose.animation.core.animateFloat
import androidx.compose.animation.core.infiniteRepeatable
import androidx.compose.animation.core.rememberInfiniteTransition
import androidx.compose.animation.core.tween
import androidx.compose.foundation.Canvas
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.ui.Modifier
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.graphics.Brush
import androidx.compose.ui.graphics.Color

/** Very subtle animated bubbles; no image or network resource is required. */
@Composable
fun WaterBackground(content: @Composable () -> Unit) {
    val transition = rememberInfiniteTransition(label = "water-background")
    val drift by transition.animateFloat(
        initialValue = -0.08f,
        targetValue = 0.08f,
        animationSpec = infiniteRepeatable(tween(9_000), RepeatMode.Reverse),
        label = "water-drift",
    )
    Box(modifier = Modifier.fillMaxSize()) {
        Canvas(modifier = Modifier.fillMaxSize()) {
            drawRect(
                brush = Brush.verticalGradient(
                    listOf(Color(0xFF07141F), Color(0xFF0A2430), Color(0xFF071118)),
                ),
            )
            drawCircle(
                color = Color(0xFF1B8790).copy(alpha = 0.12f),
                radius = size.minDimension * 0.38f,
                center = Offset(size.width * (0.18f + drift), size.height * 0.18f),
            )
            drawCircle(
                color = Color(0xFF3977A6).copy(alpha = 0.10f),
                radius = size.minDimension * 0.46f,
                center = Offset(size.width * (0.88f - drift), size.height * 0.78f),
            )
        }
        content()
    }
}