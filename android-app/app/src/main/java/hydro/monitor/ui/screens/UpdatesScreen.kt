package hydro.monitor.ui.screens

import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.verticalScroll
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Text
import androidx.compose.material3.TextButton
import androidx.compose.material3.Button
import androidx.compose.material3.OutlinedButton
import androidx.compose.material3.OutlinedTextField
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.fillMaxHeight
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.background
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.collectAsState
import androidx.compose.runtime.getValue
import androidx.compose.runtime.setValue
import androidx.compose.ui.Modifier
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.text.input.KeyboardType
import androidx.compose.ui.text.input.PasswordVisualTransformation
import androidx.compose.foundation.text.KeyboardOptions
import androidx.compose.ui.unit.dp
import hydro.monitor.BuildConfig
import hydro.monitor.HydroMonitorViewModel
import hydro.monitor.R
import hydro.monitor.domain.model.HydroStatus
import hydro.monitor.domain.update.AppUpdateInfo
import hydro.monitor.domain.update.ControllerUpdateInfo
import hydro.monitor.domain.update.ControllerUpdateFailure
import hydro.monitor.domain.update.UpdateAvailability
import hydro.monitor.domain.update.UpdateArtifactState
import hydro.monitor.domain.update.UpdateCheckStatus
import hydro.monitor.domain.update.UpdateCheckFailure
import hydro.monitor.domain.update.UpdateChannel
import hydro.monitor.domain.update.UpdateEvaluator
import hydro.monitor.domain.update.UpdateState
import hydro.monitor.domain.update.shouldAutoCheckWhenUpdatesScreenOpens
import hydro.monitor.ui.components.GlassCard

/** Shows installed versions and coordinates verified catalog and local update actions. */
@Composable
fun UpdatesScreen(viewModel: HydroMonitorViewModel, onBack: () -> Unit, onInstallApk: (String) -> Unit = {}) {
    val state by viewModel.state.collectAsState()
    val catalogState = state.updates
    val catalog = catalogState.catalog
    val appUpdate = catalog?.app
    val controllerUpdate = catalog?.controller
    var appDownloadStarted by androidx.compose.runtime.remember { androidx.compose.runtime.mutableStateOf(false) }

    LaunchedEffect(Unit) {
        if (shouldAutoCheckWhenUpdatesScreenOpens(catalogState.channel)) {
            viewModel.checkUpdates(UpdateChannel.STABLE)
        }
    }

    LaunchedEffect(catalogState.appArtifactState, catalogState.appArtifactName) {
        if (catalogState.appArtifactState == UpdateArtifactState.DOWNLOADING) {
            appDownloadStarted = true
        }
        if (catalogState.appArtifactState == UpdateArtifactState.READY &&
            catalogState.appArtifactName != null &&
            appDownloadStarted
        ) {
            appDownloadStarted = false
            onInstallApk(catalogState.appArtifactName)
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
        Text(stringResource(R.string.settings_updates_title), style = MaterialTheme.typography.titleLarge)
        Text(
            stringResource(R.string.settings_updates_explanation),
            color = MaterialTheme.colorScheme.onSurfaceVariant,
        )
        CatalogStatusCard(catalogState, viewModel)
        AppUpdateCard(appUpdate, catalogState, viewModel, onInstallApk)
        ControllerUpdateCard(state.status, controllerUpdate, catalogState, viewModel)
        WhatNewCard(catalogState)
    }
}

@Composable
private fun CatalogStatusCard(updateState: UpdateState, viewModel: HydroMonitorViewModel) {
    GlassCard {
        Text(stringResource(R.string.updates_catalog_title), style = MaterialTheme.typography.titleMedium)
        Text(
            text = when (updateState.checkStatus) {
                UpdateCheckStatus.NOT_CHECKED -> stringResource(R.string.updates_catalog_not_checked)
                UpdateCheckStatus.CHECKING -> stringResource(R.string.updates_catalog_checking)
                UpdateCheckStatus.READY -> stringResource(R.string.updates_catalog_ready)
                UpdateCheckStatus.ERROR -> stringResource(R.string.updates_catalog_error)
            },
            modifier = Modifier.padding(top = 6.dp),
            color = MaterialTheme.colorScheme.onSurfaceVariant,
        )
        Text(stringResource(R.string.updates_channel), modifier = Modifier.padding(top = 10.dp))
        UpdateChannelSelector(updateState.channel, viewModel::selectUpdateChannel)
        TextButton(onClick = { viewModel.checkUpdates(updateState.channel) }) {
            Text(stringResource(R.string.updates_check))
        }
        updateState.failure?.let { failure ->
            Text(
                text = failureText(failure),
                color = MaterialTheme.colorScheme.error,
                modifier = Modifier.padding(top = 4.dp),
            )
        }
    }
}

@Composable
fun UpdateChannelSelector(selectedChannel: UpdateChannel, onChannelSelected: (UpdateChannel) -> Unit) {
    Row(modifier = Modifier.padding(top = 4.dp), horizontalArrangement = Arrangement.spacedBy(8.dp)) {
        if (selectedChannel == UpdateChannel.STABLE) {
            Button(onClick = { onChannelSelected(UpdateChannel.STABLE) }) {
                Text(stringResource(R.string.updates_channel_stable))
            }
        } else {
            OutlinedButton(onClick = { onChannelSelected(UpdateChannel.STABLE) }) {
                Text(stringResource(R.string.updates_channel_stable))
            }
        }
        if (selectedChannel == UpdateChannel.BETA) {
            Button(onClick = { onChannelSelected(UpdateChannel.BETA) }) {
                Text(stringResource(R.string.updates_channel_beta))
            }
        } else {
            OutlinedButton(onClick = { onChannelSelected(UpdateChannel.BETA) }) {
                Text(stringResource(R.string.updates_channel_beta))
            }
        }
    }
}

@Composable
private fun failureText(failure: UpdateCheckFailure): String = when (failure) {
    UpdateCheckFailure.KEY_NOT_CONFIGURED -> stringResource(R.string.updates_failure_key)
    UpdateCheckFailure.SIGNATURE_INVALID -> stringResource(R.string.updates_failure_signature)
    UpdateCheckFailure.NETWORK -> stringResource(R.string.updates_failure_network)
    UpdateCheckFailure.INVALID_CATALOG,
    UpdateCheckFailure.UNSUPPORTED_CATALOG,
    -> stringResource(R.string.updates_failure_catalog)
}

@Composable
private fun controllerFailureText(failure: ControllerUpdateFailure): String = when (failure) {
    ControllerUpdateFailure.INVALID_IP -> stringResource(R.string.updates_controller_failure_invalid_ip)
    ControllerUpdateFailure.NETWORK -> stringResource(R.string.updates_controller_failure_network)
    ControllerUpdateFailure.PIN_REJECTED -> stringResource(R.string.updates_controller_failure_pin_rejected)
    ControllerUpdateFailure.PIN_LOCKED -> stringResource(R.string.updates_controller_failure_pin_locked)
    ControllerUpdateFailure.MANIFEST_INVALID -> stringResource(R.string.updates_controller_failure_manifest)
    ControllerUpdateFailure.KEY_NOT_CONFIGURED -> stringResource(R.string.updates_controller_failure_key)
    ControllerUpdateFailure.SIGNATURE_INVALID -> stringResource(R.string.updates_controller_failure_signature)
    ControllerUpdateFailure.INCOMPATIBLE -> stringResource(R.string.updates_controller_failure_incompatible)
    ControllerUpdateFailure.HASH_MISMATCH -> stringResource(R.string.updates_controller_failure_hash)
    ControllerUpdateFailure.UPLOAD_TOO_LARGE -> stringResource(R.string.updates_controller_failure_upload_too_large)
    ControllerUpdateFailure.SAFE_STATE_REQUIRED -> stringResource(R.string.updates_controller_failure_safe_state)
    ControllerUpdateFailure.LOW_LEVEL_LATCHED -> stringResource(R.string.updates_controller_failure_low_level)
    ControllerUpdateFailure.SERVICE_ACTIVE -> stringResource(R.string.updates_controller_failure_service)
    ControllerUpdateFailure.SESSION_EXPIRED -> stringResource(R.string.updates_controller_failure_session_expired)
    ControllerUpdateFailure.SESSION_RECOVERY_DISCARDED -> stringResource(R.string.updates_controller_failure_recovery_discarded)
    ControllerUpdateFailure.UPLOAD_ABORTED -> stringResource(R.string.updates_controller_failure_upload_aborted)
    ControllerUpdateFailure.CONTROLLER_ERROR -> stringResource(R.string.updates_controller_failure_controller)
    ControllerUpdateFailure.UPDATE_STATUS_INVALID -> stringResource(R.string.updates_controller_failure_status)
    ControllerUpdateFailure.REBOOT_TIMEOUT -> stringResource(R.string.updates_controller_failure_reboot_timeout)
    ControllerUpdateFailure.REBOOT_VERSION_MISMATCH -> stringResource(R.string.updates_controller_failure_reboot_version)
}

@Composable
private fun AppUpdateCard(
    candidate: AppUpdateInfo?,
    updateState: UpdateState,
    viewModel: HydroMonitorViewModel,
    onInstallApk: (String) -> Unit,
) {
    val availability = if (updateState.checkStatus == UpdateCheckStatus.READY) {
        UpdateEvaluator.app(BuildConfig.VERSION_CODE, candidate)
    } else {
        UpdateAvailability.NO_DATA
    }
    GlassCard {
        Text(stringResource(R.string.updates_app_title), style = MaterialTheme.typography.titleMedium)
        UpdateRow(stringResource(R.string.updates_installed_version), BuildConfig.VERSION_NAME)
        UpdateAvailabilityRow(availability, BuildConfig.VERSION_NAME)
        if (availability == UpdateAvailability.AVAILABLE) {
            Button(
                onClick = {
                    if (updateState.appArtifactState == UpdateArtifactState.READY && updateState.appArtifactName != null) {
                        onInstallApk(updateState.appArtifactName)
                    } else {
                        viewModel.downloadAppUpdate()
                    }
                },
                enabled = updateState.appArtifactState != UpdateArtifactState.DOWNLOADING &&
                    updateState.appArtifactState != UpdateArtifactState.UPLOADING,
            ) {
                Text(stringResource(R.string.updates_download_install))
            }
        }
        if (updateState.appArtifactState != UpdateArtifactState.NOT_STARTED) {
            ArtifactStateRow(
                label = stringResource(R.string.updates_app_download_state),
                state = updateState.appArtifactState,
                progress = updateState.appProgressPercent,
            )
        }
    }
}

@Composable
private fun ControllerUpdateCard(
    status: HydroStatus?,
    candidate: ControllerUpdateInfo?,
    updateState: UpdateState,
    viewModel: HydroMonitorViewModel,
) {
    var ip by androidx.compose.runtime.remember { androidx.compose.runtime.mutableStateOf(updateState.controllerIp ?: status?.net?.ip.orEmpty()) }
    val currentFirmware = updateState.controllerInfo?.firmwareVersion ?: status?.firmwareVersion ?: status?.firmware
    val availability = if (updateState.checkStatus == UpdateCheckStatus.READY) {
        UpdateEvaluator.controller(currentFirmware, candidate, updateState.controllerInfo?.model)
    } else {
        UpdateAvailability.NO_DATA
    }
    GlassCard {
        Text(stringResource(R.string.updates_controller_title), style = MaterialTheme.typography.titleMedium)
        UpdateRow(
            stringResource(R.string.updates_firmware_version),
            currentFirmware ?: stringResource(R.string.updates_no_controller_status),
        )
        UpdateRow(
            stringResource(R.string.updates_web_version),
            updateState.controllerInfo?.webVersion ?: status?.webVersion ?: stringResource(R.string.updates_no_controller_status),
        )
        UpdateAvailabilityRow(availability, currentFirmware)
        if (updateState.controllerArtifactState != UpdateArtifactState.NOT_STARTED) {
            ArtifactStateRow(
                label = stringResource(R.string.updates_controller_download_state),
                state = updateState.controllerArtifactState,
                progress = updateState.controllerProgressPercent,
            )
        }
        if (updateState.checkStatus == UpdateCheckStatus.READY && candidate != null) {
            OutlinedTextField(value = ip, onValueChange = { ip = it }, label = { Text(stringResource(R.string.updates_controller_ip)) })
            Text(
                stringResource(R.string.updates_controller_check_explanation),
                modifier = Modifier.padding(top = 4.dp),
                color = MaterialTheme.colorScheme.onSurfaceVariant,
                style = MaterialTheme.typography.bodySmall,
            )
            OutlinedButton(
                onClick = { viewModel.loadControllerInfo(ip) },
                enabled = !updateState.controllerInfoLoading,
            ) {
                Text(
                    if (updateState.controllerInfoLoading) stringResource(R.string.updates_controller_loading)
                    else stringResource(R.string.updates_controller_check),
                )
            }
        }
        if (availability == UpdateAvailability.AVAILABLE) {
            var pin by androidx.compose.runtime.remember { androidx.compose.runtime.mutableStateOf("") }
            OutlinedTextField(
                value = pin,
                onValueChange = { value -> pin = value.filter(Char::isDigit).take(6) },
                label = { Text(stringResource(R.string.updates_controller_pin)) },
                keyboardOptions = KeyboardOptions(keyboardType = KeyboardType.NumberPassword),
                visualTransformation = PasswordVisualTransformation(),
            )
            Button(
                onClick = { viewModel.flashController(pin, ip) },
                enabled = updateState.controllerArtifactState != UpdateArtifactState.DOWNLOADING &&
                    updateState.controllerArtifactState != UpdateArtifactState.UPLOADING &&
                    !updateState.controllerInfoLoading,
            ) { Text(stringResource(R.string.updates_flash_controller)) }
        }
        updateState.controllerFailure?.let { failure ->
            Text(
                controllerFailureText(failure),
                color = MaterialTheme.colorScheme.error,
                modifier = Modifier.padding(top = 6.dp),
            )
        }
    }
}

@Composable
private fun UpdateRow(label: String, value: String) {
    Text(
        text = "$label: $value",
        modifier = Modifier.padding(top = 6.dp),
        style = MaterialTheme.typography.bodyMedium,
    )
}

@Composable
private fun UpdateAvailabilityRow(availability: UpdateAvailability, currentVersion: String?) {
    val text = when (availability) {
        UpdateAvailability.NO_DATA -> stringResource(R.string.updates_status_no_catalog)
        UpdateAvailability.CURRENT -> stringResource(R.string.updates_status_current, currentVersion ?: "—")
        UpdateAvailability.AVAILABLE -> stringResource(R.string.updates_status_available)
        UpdateAvailability.INCOMPATIBLE -> stringResource(R.string.updates_status_incompatible)
        UpdateAvailability.INVALID -> stringResource(R.string.updates_status_invalid)
        UpdateAvailability.DOWNGRADE_BLOCKED -> stringResource(R.string.updates_status_downgrade_blocked)
    }
    Text(
        text = text,
        modifier = Modifier.padding(top = 8.dp),
        color = MaterialTheme.colorScheme.primary,
        style = MaterialTheme.typography.bodyMedium,
    )
}

@Composable
private fun ArtifactStateRow(label: String, state: UpdateArtifactState, progress: Int = 0) {
    val text = when (state) {
        UpdateArtifactState.NOT_STARTED -> stringResource(R.string.updates_artifact_not_started)
        UpdateArtifactState.DOWNLOADING -> stringResource(R.string.updates_artifact_downloading)
        UpdateArtifactState.UPLOADING -> stringResource(R.string.updates_artifact_uploading)
        UpdateArtifactState.READY -> stringResource(R.string.updates_artifact_ready)
        UpdateArtifactState.VERIFYING -> stringResource(R.string.updates_artifact_verifying)
        UpdateArtifactState.INSTALLING -> stringResource(R.string.updates_artifact_installing)
        UpdateArtifactState.SUCCEEDED -> stringResource(R.string.updates_artifact_succeeded)
        UpdateArtifactState.FAILED -> stringResource(R.string.updates_artifact_failed)
    }
    val transferring = state == UpdateArtifactState.DOWNLOADING || state == UpdateArtifactState.UPLOADING
    Column(modifier = Modifier.padding(top = 6.dp)) {
        Text(
            text = if (transferring) "$label: $text ($progress%)" else "$label: $text",
            color = MaterialTheme.colorScheme.onSurfaceVariant,
            style = MaterialTheme.typography.bodySmall,
        )
        if (transferring) ArtifactProgressBar(progress)
    }
}

@Composable
private fun ArtifactProgressBar(progress: Int) {
    androidx.compose.foundation.layout.Box(
        modifier = Modifier
            .fillMaxWidth()
            .padding(top = 4.dp)
            .height(6.dp)
            .background(MaterialTheme.colorScheme.surfaceVariant, androidx.compose.foundation.shape.RoundedCornerShape(3.dp)),
    ) {
        androidx.compose.foundation.layout.Box(
            modifier = Modifier
                .fillMaxWidth(progress.coerceIn(0, 100) / 100f)
                .fillMaxHeight()
                .background(MaterialTheme.colorScheme.primary, androidx.compose.foundation.shape.RoundedCornerShape(3.dp)),
        )
    }
}

@Composable
private fun WhatNewCard(updateState: UpdateState) {
    val history = updateState.catalog?.history.orEmpty()
    if (history.isEmpty()) return
    GlassCard {
        Text(stringResource(R.string.updates_whats_new_title), style = MaterialTheme.typography.titleMedium)
        Text(
            stringResource(R.string.updates_whats_new_explanation),
            modifier = Modifier.padding(top = 4.dp),
            color = MaterialTheme.colorScheme.onSurfaceVariant,
            style = MaterialTheme.typography.bodySmall,
        )
        history.forEach { release ->
            Text(
                text = "${if (release.product == "android") "Hydro Monitor" else "Контроллер"} ${release.version}",
                modifier = Modifier.padding(top = 10.dp),
                style = MaterialTheme.typography.labelLarge,
            )
            release.releaseNotes.forEach { note ->
                Text("• $note", modifier = Modifier.padding(top = 3.dp), style = MaterialTheme.typography.bodySmall)
            }
        }
    }
}