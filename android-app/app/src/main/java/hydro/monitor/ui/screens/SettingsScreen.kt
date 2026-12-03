package hydro.monitor.ui.screens

import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.verticalScroll
import androidx.compose.material3.ListItem
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.ui.Modifier
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.unit.dp
import hydro.monitor.R

/** Settings index with separate connection and background-permission entries. */
@Composable
fun SettingsScreen(onNavigate: (String) -> Unit) {
    Column(
        modifier = Modifier
            .fillMaxSize()
            .verticalScroll(rememberScrollState())
            .padding(16.dp),
        verticalArrangement = Arrangement.spacedBy(12.dp),
    ) {
        Text(stringResource(R.string.screen_settings), style = MaterialTheme.typography.headlineSmall)
        Text(
            stringResource(R.string.settings_index_summary),
            color = MaterialTheme.colorScheme.onSurfaceVariant,
            style = MaterialTheme.typography.bodyMedium,
        )
        ListItem(
            modifier = Modifier.clickable { onNavigate("settings/connection") },
            headlineContent = { Text(stringResource(R.string.settings_connection_title)) },
            supportingContent = { Text(stringResource(R.string.settings_connection_summary)) },
        )
        ListItem(
            modifier = Modifier.clickable { onNavigate("settings/background") },
            headlineContent = { Text(stringResource(R.string.settings_background_screen_title)) },
            supportingContent = { Text(stringResource(R.string.settings_background_screen_summary)) },
        )
        ListItem(
            modifier = Modifier.clickable { onNavigate("settings/event-notifications") },
            headlineContent = { Text(stringResource(R.string.settings_event_notifications_title)) },
            supportingContent = { Text(stringResource(R.string.settings_event_notifications_summary)) },
        )
        ListItem(
            modifier = Modifier.clickable { onNavigate("settings/updates") },
            headlineContent = { Text(stringResource(R.string.settings_updates_title)) },
            supportingContent = { Text(stringResource(R.string.settings_updates_summary)) },
        )
        ListItem(
            modifier = Modifier.clickable { onNavigate("about") },
            headlineContent = { Text(stringResource(R.string.screen_about)) },
            supportingContent = { Text(stringResource(R.string.about_description)) },
        )
    }
}