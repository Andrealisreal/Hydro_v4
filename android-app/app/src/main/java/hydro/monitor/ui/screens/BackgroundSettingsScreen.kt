package hydro.monitor.ui.screens

import android.Manifest
import android.content.Intent
import android.content.pm.PackageManager
import android.net.Uri
import android.provider.Settings
import androidx.activity.compose.rememberLauncherForActivityResult
import androidx.activity.result.contract.ActivityResultContracts
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.verticalScroll
import androidx.compose.material3.Button
import androidx.compose.material3.ListItem
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Switch
import androidx.compose.material3.Text
import androidx.compose.material3.TextButton
import androidx.compose.runtime.Composable
import androidx.compose.runtime.DisposableEffect
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.collectAsState
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Modifier
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.unit.dp
import androidx.lifecycle.LifecycleOwner
import hydro.monitor.HydroMonitorViewModel
import hydro.monitor.R
import hydro.monitor.domain.connection.BackgroundMonitoringAction
import hydro.monitor.domain.connection.BackgroundMonitoringPolicy
import hydro.monitor.service.HydroMqttService
import androidx.lifecycle.Lifecycle
import androidx.lifecycle.LifecycleEventObserver

/** Controls real notification permission and app-level background monitoring switches. */
@Composable
fun BackgroundSettingsScreen(viewModel: HydroMonitorViewModel, onBack: () -> Unit) {
    val state by viewModel.state.collectAsState()
    val context = LocalContext.current
    val lifecycleOwner = context as? LifecycleOwner
    var notificationGranted by remember {
        mutableStateOf(context.checkSelfPermission(Manifest.permission.POST_NOTIFICATIONS) == PackageManager.PERMISSION_GRANTED)
    }
    val notificationPermissionLauncher = rememberLauncherForActivityResult(
        ActivityResultContracts.RequestPermission(),
    ) { granted ->
        notificationGranted = granted
        if (granted && state.backgroundMonitoringEnabled && state.profile != null && state.passwordPresent) {
            HydroMqttService.start(context)
        }
    }

    DisposableEffect(lifecycleOwner) {
        if (lifecycleOwner == null) return@DisposableEffect onDispose { }
        val observer = LifecycleEventObserver { _, event ->
            if (event == Lifecycle.Event.ON_RESUME) {
                notificationGranted = context.checkSelfPermission(Manifest.permission.POST_NOTIFICATIONS) == PackageManager.PERMISSION_GRANTED
            }
        }
        lifecycleOwner.lifecycle.addObserver(observer)
        onDispose { lifecycleOwner.lifecycle.removeObserver(observer) }
    }

    LaunchedEffect(state.backgroundMonitoringEnabled, notificationGranted) {
        when (BackgroundMonitoringPolicy.action(state.backgroundMonitoringEnabled)) {
            BackgroundMonitoringAction.START_BACKGROUND_SERVICE -> {
                if (notificationGranted && state.profile != null && state.passwordPresent) {
                    HydroMqttService.start(context)
                }
            }
            BackgroundMonitoringAction.KEEP_FOREGROUND_RUNTIME -> HydroMqttService.stop(context)
        }
    }

    Column(
        modifier = Modifier
            .fillMaxSize()
            .verticalScroll(rememberScrollState())
            .padding(16.dp),
        verticalArrangement = Arrangement.spacedBy(12.dp),
    ) {
        TextButton(onClick = onBack) { Text(stringResource(R.string.settings_back)) }
        Text(stringResource(R.string.settings_background_screen_title), style = MaterialTheme.typography.titleLarge)
        Text(
            stringResource(R.string.settings_background_explanation),
            color = MaterialTheme.colorScheme.onSurfaceVariant,
            style = MaterialTheme.typography.bodyMedium,
        )
        ListItem(
            headlineContent = { Text(stringResource(R.string.settings_notifications_title)) },
            supportingContent = {
                Text(
                    stringResource(
                        if (notificationGranted) R.string.settings_notifications_granted
                        else R.string.settings_notifications_denied,
                    ),
                )
            },
            trailingContent = {
                Button(onClick = {
                    if (notificationGranted) {
                        context.startActivity(
                            Intent(Settings.ACTION_APP_NOTIFICATION_SETTINGS).apply {
                                putExtra(Settings.EXTRA_APP_PACKAGE, context.packageName)
                            },
                        )
                    } else {
                        notificationPermissionLauncher.launch(Manifest.permission.POST_NOTIFICATIONS)
                    }
                }) {
                    Text(stringResource(if (notificationGranted) R.string.settings_notifications_open else R.string.settings_notifications_enable))
                }
            },
        )
        ListItem(
            headlineContent = { Text(stringResource(R.string.settings_background_title)) },
            supportingContent = { Text(stringResource(R.string.settings_background_summary)) },
            trailingContent = {
                Switch(
                    checked = state.backgroundMonitoringEnabled,
                    onCheckedChange = viewModel::setBackgroundMonitoringEnabled,
                )
            },
        )
        ListItem(
            headlineContent = { Text(stringResource(R.string.settings_autostart_title)) },
            supportingContent = { Text(stringResource(R.string.settings_autostart_summary)) },
            trailingContent = {
                Switch(
                    checked = state.autoStartEnabled,
                    onCheckedChange = viewModel::setAutoStartEnabled,
                )
            },
        )
        Button(
            onClick = {
                context.startActivity(
                    Intent(Settings.ACTION_APPLICATION_DETAILS_SETTINGS).apply {
                        data = Uri.parse("package:${context.packageName}")
                    },
                )
            },
            modifier = Modifier.fillMaxWidth(),
        ) {
            Text(stringResource(R.string.settings_open_system))
        }
        Text(
            stringResource(R.string.settings_background_system_note),
            color = MaterialTheme.colorScheme.onSurfaceVariant,
            style = MaterialTheme.typography.bodySmall,
        )
    }
}