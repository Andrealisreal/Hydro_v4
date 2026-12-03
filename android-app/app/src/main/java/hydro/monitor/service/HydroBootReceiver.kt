package hydro.monitor.service

import android.content.BroadcastReceiver
import android.content.Context
import android.content.Intent
import android.content.pm.PackageManager
import hydro.monitor.data.profile.ProfileRepositoryFactory
import hydro.monitor.domain.connection.BackgroundStartPolicy
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.Job
import kotlinx.coroutines.cancel
import kotlinx.coroutines.flow.first
import kotlinx.coroutines.launch

/** Starts the visible monitor after reboot when the user left auto-start enabled. */
class HydroBootReceiver : BroadcastReceiver() {
    override fun onReceive(context: Context, intent: Intent?) {
        if (intent?.action != Intent.ACTION_BOOT_COMPLETED) return

        val pendingResult = goAsync()
        val scope = CoroutineScope(Job() + Dispatchers.IO)
        scope.launch {
            try {
                val repository = ProfileRepositoryFactory.create(context.applicationContext)
                val shouldStart = BackgroundStartPolicy.shouldStart(
                    hasProfile = repository.profile.first() != null,
                    passwordPresent = repository.loadPassword() != null,
                    backgroundMonitoringEnabled = repository.backgroundMonitoringEnabled.first(),
                    autoStartEnabled = repository.autoStartEnabled.first(),
                    notificationPermissionGranted = context.checkSelfPermission(
                        android.Manifest.permission.POST_NOTIFICATIONS,
                    ) == PackageManager.PERMISSION_GRANTED,
                )
                if (shouldStart) HydroMqttService.start(context.applicationContext)
            } finally {
                pendingResult.finish()
                scope.cancel()
            }
        }
    }
}