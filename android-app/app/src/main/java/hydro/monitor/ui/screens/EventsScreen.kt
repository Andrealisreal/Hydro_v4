package hydro.monitor.ui.screens

import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.lazy.LazyColumn
import androidx.compose.foundation.lazy.items
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.collectAsState
import androidx.compose.runtime.getValue
import androidx.compose.ui.Modifier
import androidx.compose.ui.unit.dp
import hydro.monitor.HydroMonitorViewModel
import androidx.compose.ui.res.stringResource
import hydro.monitor.R
import hydro.monitor.domain.text.EventTextFormatter

/** Persistent expanded event feed. */
@Composable
fun EventsScreen(viewModel: HydroMonitorViewModel) {
    val state by viewModel.state.collectAsState()
    Column(modifier = Modifier.fillMaxSize().padding(16.dp)) {
        Text(stringResource(R.string.screen_events), style = MaterialTheme.typography.headlineSmall)
        if (state.events.isEmpty()) {
            Text(stringResource(R.string.events_empty), modifier = Modifier.padding(top = 12.dp))
        } else {
            LazyColumn(verticalArrangement = Arrangement.spacedBy(8.dp), modifier = Modifier.padding(top = 12.dp)) {
                items(state.events, key = { "${it.deviceId}:${it.bootId}:${it.eventId}" }) { event ->
                    hydro.monitor.ui.components.GlassCard {
                        Text(EventTextFormatter.title(event), style = MaterialTheme.typography.titleMedium)
                        Text(EventTextFormatter.dateTime(event), modifier = Modifier.padding(top = 4.dp))
                        EventTextFormatter.duration(event)?.let {
                            Text(it, color = MaterialTheme.colorScheme.onSurfaceVariant)
                        }
                        EventTextFormatter.detail(event)?.let {
                            Text(it, color = MaterialTheme.colorScheme.onSurfaceVariant)
                        }
                    }
                }
            }
        }
    }
}
