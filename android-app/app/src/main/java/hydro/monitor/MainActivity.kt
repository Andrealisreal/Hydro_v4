package hydro.monitor

import android.os.Bundle
import android.Manifest
import android.content.Intent
import android.content.pm.PackageManager
import hydro.monitor.data.update.ArtifactInstaller
import java.io.File
import androidx.activity.ComponentActivity
import androidx.activity.result.contract.ActivityResultContracts
import androidx.activity.compose.setContent
import androidx.activity.enableEdgeToEdge
import androidx.lifecycle.repeatOnLifecycle
import androidx.lifecycle.Lifecycle
import androidx.activity.viewModels
import androidx.compose.runtime.mutableStateOf
import androidx.lifecycle.lifecycleScope
import hydro.monitor.ui.HydroMonitorApp
import hydro.monitor.service.HydroMqttService
import kotlinx.coroutines.flow.first
import kotlinx.coroutines.launch

/**
 * Single-activity app. All navigation lives in Compose; the activity itself
 * carries no business logic (see docs/ARCHITECTURE.md).
 */
class MainActivity : ComponentActivity() {
    private val requestedRoute = mutableStateOf<String?>(null)

    private val notificationPermissionLauncher = registerForActivityResult(
        ActivityResultContracts.RequestPermission(),
    ) { isGranted ->
        if (isGranted) HydroMqttService.start(this)
    }

    private val viewModel: HydroMonitorViewModel by viewModels {
        HydroMonitorViewModel.factory(application as HydroApplication)
    }

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        enableEdgeToEdge()
        requestedRoute.value = routeFromIntent(intent)
        startDefaultMonitor()
        setContent {
            HydroMonitorApp(
                viewModel = viewModel,
                requestedRoute = requestedRoute.value,
                onRouteConsumed = { requestedRoute.value = null },
                onInstallApk = { name ->
                    val file = File(filesDir, "updates/artifacts/$name")
                    startActivity(ArtifactInstaller(this).intentFor(file))
                },
            )
        }
    }

    override fun onNewIntent(intent: Intent) {
        super.onNewIntent(intent)
        setIntent(intent)
        requestedRoute.value = routeFromIntent(intent)
    }

    private fun routeFromIntent(intent: Intent?): String? = when (
        intent?.getStringExtra(EXTRA_NOTIFICATION_DESTINATION)
    ) {
        "UPDATES" -> "settings/updates"
        else -> null
    }

    private fun startDefaultMonitor() {
        lifecycleScope.launch {
            repeatOnLifecycle(Lifecycle.State.CREATED) {
                val runtimeState = (application as HydroApplication).runtime.state.first {
                    it.profile != null && it.passwordPresent
                }
                if (!runtimeState.backgroundMonitoringEnabled) return@repeatOnLifecycle
                if (checkSelfPermission(Manifest.permission.POST_NOTIFICATIONS) == PackageManager.PERMISSION_GRANTED) {
                    HydroMqttService.start(this@MainActivity)
                } else {
                    notificationPermissionLauncher.launch(Manifest.permission.POST_NOTIFICATIONS)
                }
            }
        }
    }

    companion object {
        const val EXTRA_NOTIFICATION_DESTINATION = "hydro.monitor.notification_destination"
    }
}
