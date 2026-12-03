package hydro.monitor.ui.screens

import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.verticalScroll
import androidx.compose.material3.Button
import androidx.compose.material3.Card
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.OutlinedTextField
import androidx.compose.material3.Text
import androidx.compose.material3.TextButton
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.collectAsState
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.saveable.rememberSaveable
import androidx.compose.runtime.setValue
import androidx.compose.ui.Modifier
import androidx.compose.ui.text.input.PasswordVisualTransformation
import androidx.compose.ui.unit.dp
import hydro.monitor.HydroMonitorViewModel
import androidx.compose.ui.res.stringResource
import hydro.monitor.R
import hydro.monitor.domain.model.ConnectionState
import hydro.monitor.domain.profile.ClientIdGenerator
import hydro.monitor.domain.profile.ConnectionProfile
import hydro.monitor.ui.messageRes

/** Connection profile editor and read-only MQTT connection state. */
@Composable
fun ConnectionScreen(viewModel: HydroMonitorViewModel, onBack: () -> Unit) {
    val state by viewModel.state.collectAsState()
    val savedProfile = state.profile
    var host by rememberSaveable(savedProfile?.host) { mutableStateOf(savedProfile?.host ?: "m6.wqtt.ru") }
    var port by rememberSaveable(savedProfile?.port) { mutableStateOf(savedProfile?.port?.toString() ?: "21189") }
    var username by rememberSaveable(savedProfile?.username) { mutableStateOf(savedProfile?.username ?: "") }
    // Do not include credentials in Compose's saved-instance-state bundle.
    var password by remember { mutableStateOf("") }
    var rootTopic by rememberSaveable(savedProfile?.rootTopic) { mutableStateOf(savedProfile?.rootTopic ?: "hydro") }
    var deviceId by rememberSaveable(savedProfile?.deviceId) { mutableStateOf(savedProfile?.deviceId ?: "hydro") }
    var clientId by rememberSaveable(savedProfile?.clientId) {
        mutableStateOf(savedProfile?.clientId ?: ClientIdGenerator.generate())
    }

    LaunchedEffect(savedProfile?.clientId) {
        if (savedProfile != null) clientId = savedProfile.clientId
    }

    Column(
        modifier = Modifier.fillMaxSize().verticalScroll(rememberScrollState()).padding(16.dp),
        verticalArrangement = Arrangement.spacedBy(12.dp),
    ) {
        TextButton(onClick = onBack) { Text(stringResource(R.string.settings_back)) }
        Text(stringResource(R.string.settings_connection_title), style = MaterialTheme.typography.titleLarge)
        Text(stringResource(R.string.connection_tls_only), color = MaterialTheme.colorScheme.onSurfaceVariant)
        ProfileField(stringResource(R.string.connection_host), host) { host = it }
        ProfileField(stringResource(R.string.connection_port), port) { port = it }
        ProfileField(stringResource(R.string.connection_username), username) { username = it }
        OutlinedTextField(
            value = password,
            onValueChange = { password = it },
            label = { Text(stringResource(R.string.connection_password)) },
            visualTransformation = PasswordVisualTransformation(),
            singleLine = true,
            modifier = Modifier.fillMaxWidth(),
            supportingText = if (state.passwordPresent) {
                { Text(stringResource(R.string.connection_password_saved)) }
            } else null,
        )
        ProfileField(stringResource(R.string.connection_root_topic), rootTopic) { rootTopic = it }
        ProfileField(stringResource(R.string.connection_device_id), deviceId) { deviceId = it }
        ProfileField(stringResource(R.string.connection_client_id), clientId) { clientId = it }

        if (state.validationErrors.isNotEmpty()) {
            Card(modifier = Modifier.fillMaxWidth()) {
                Column(modifier = Modifier.padding(12.dp), verticalArrangement = Arrangement.spacedBy(4.dp)) {
                    state.validationErrors.forEach { error ->
                        Text(stringResource(error.messageRes()), color = MaterialTheme.colorScheme.error)
                    }
                }
            }
        }
        Text(
            stringResource(state.connectionState.messageRes()),
            style = MaterialTheme.typography.titleMedium,
        )
        state.connectionFailure?.let { failure ->
            Text(stringResource(failure.messageRes()), color = MaterialTheme.colorScheme.error)
        }
        if (state.message == hydro.monitor.domain.state.MonitorMessage.CREDENTIAL_STORAGE_ERROR) {
            Text(stringResource(R.string.connection_failure_storage), color = MaterialTheme.colorScheme.error)
        }
        Button(
            onClick = {
                viewModel.saveAndConnect(
                    ConnectionProfile(
                        host = host.trim(),
                        port = port.toIntOrNull() ?: 0,
                        username = username.trim(),
                        rootTopic = rootTopic.trim(),
                        deviceId = deviceId.trim(),
                        clientId = clientId.trim(),
                    ),
                    password,
                )
            },
            enabled = state.connectionState != ConnectionState.CONNECTING,
            modifier = Modifier.fillMaxWidth(),
        ) {
            Text(stringResource(R.string.connection_save_connect))
        }
        TextButton(
            onClick = viewModel::disconnect,
            enabled = state.connectionState != ConnectionState.DISCONNECTED,
            modifier = Modifier.fillMaxWidth(),
        ) {
            Text(stringResource(R.string.connection_disconnect))
        }
    }
}

@Composable
private fun ProfileField(label: String, value: String, onValueChange: (String) -> Unit) {
    OutlinedTextField(
        value = value,
        onValueChange = onValueChange,
        label = { Text(label) },
        singleLine = true,
        modifier = Modifier.fillMaxWidth(),
    )
}
