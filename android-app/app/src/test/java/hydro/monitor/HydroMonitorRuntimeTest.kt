package hydro.monitor

import hydro.monitor.data.profile.ProfileRepository
import hydro.monitor.data.event.EventHistoryRepository
import hydro.monitor.data.telemetry.TelemetryHistoryRepository
import hydro.monitor.domain.model.HydroEvent
import hydro.monitor.domain.model.EventType
import hydro.monitor.domain.model.TelemetrySample
import hydro.monitor.domain.notifications.EventNotificationSettings
import hydro.monitor.domain.connection.MqttConnectionManager
import hydro.monitor.domain.mqtt.ConnectOutcome
import hydro.monitor.domain.mqtt.MqttInboundMessage
import hydro.monitor.domain.mqtt.TransportConfig
import hydro.monitor.domain.profile.ConnectionProfile
import hydro.monitor.domain.notifications.NotificationChannel
import hydro.monitor.domain.update.AppUpdateInfo
import hydro.monitor.domain.update.UpdateCatalog
import hydro.monitor.domain.update.UpdateCatalogResult
import hydro.monitor.domain.update.UpdateCatalogSource
import hydro.monitor.domain.update.UpdateChannel
import hydro.monitor.mqtt.MqttTransport
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.Job
import kotlinx.coroutines.async
import kotlinx.coroutines.flow.Flow
import kotlinx.coroutines.flow.MutableSharedFlow
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.flow.first
import kotlinx.coroutines.runBlocking
import kotlinx.coroutines.yield
import kotlin.test.Test
import kotlin.test.assertEquals

class HydroMonitorRuntimeTest {
    @Test
    fun `repeated start keeps one mqtt session`() = runBlocking {
        val profile = ConnectionProfile(
            host = "broker.example",
            port = 21189,
            username = "monitor",
            rootTopic = "hydro",
            deviceId = "hydro-01",
            clientId = "hydro-android-test",
        )
        val repository = FakeProfileRepository(profile)
        val transport = FakeTransport()
        val runtimeScope = CoroutineScope(Job() + Dispatchers.Default)
        val runtime = HydroMonitorRuntime(
            profileRepository = repository,
            eventHistoryRepository = FakeEventHistoryRepository(),
            connectionManager = MqttConnectionManager(transport),
            telemetryHistoryRepository = FakeTelemetryHistoryRepository(),
            scope = runtimeScope,
        )

        runtime.start(allowWhenBackgroundDisabled = true)
        runtime.start(allowWhenBackgroundDisabled = true)
        runtime.state.first { it.connectionState == hydro.monitor.domain.model.ConnectionState.CONNECTED }

        assertEquals(1, transport.connectCalls)
        runtime.stop()
        runtimeScope.coroutineContext[Job]?.cancel()
        Unit
    }

    @Test
    fun `background stable check does not replace selected beta catalog and notifies stable update`() = runBlocking {
        val runtimeScope = CoroutineScope(Job() + Dispatchers.Default)
        val runtime = HydroMonitorRuntime(
            profileRepository = FakeProfileRepository(null),
            eventHistoryRepository = FakeEventHistoryRepository(),
            connectionManager = MqttConnectionManager(FakeTransport()),
            telemetryHistoryRepository = FakeTelemetryHistoryRepository(),
            updateCatalogSource = FakeUpdateCatalogSource(),
            installedAppVersionCode = 1,
            scope = runtimeScope,
        )
        runtime.selectUpdateChannel(UpdateChannel.BETA)
        val notification = async { runtime.notifications.first() }
        yield()

        runtime.checkStableUpdatesInBackground()

        assertEquals(NotificationChannel.UPDATES, notification.await().channel)
        assertEquals(UpdateChannel.BETA, runtime.state.value.updates.channel)
        assertEquals(null, runtime.state.value.updates.catalog)
        runtimeScope.coroutineContext[Job]?.cancel()
        Unit
    }

    private class FakeProfileRepository(private val savedProfile: ConnectionProfile?) : ProfileRepository {
        override val profile = MutableStateFlow<ConnectionProfile?>(savedProfile)
        override val passwordPresent = MutableStateFlow(true)
        override val backgroundMonitoringEnabled = MutableStateFlow(true)
        override val autoStartEnabled = MutableStateFlow(true)
        override val eventNotificationSettings = MutableStateFlow(EventNotificationSettings())

        override suspend fun save(profile: ConnectionProfile, password: String?) = Unit
        override suspend fun loadPassword(): String? = "password"
        override suspend fun setBackgroundMonitoringEnabled(enabled: Boolean) {
            backgroundMonitoringEnabled.value = enabled
        }
        override suspend fun setAutoStartEnabled(enabled: Boolean) {
            autoStartEnabled.value = enabled
        }
        override suspend fun setEventNotificationsEnabled(enabled: Boolean) {
            eventNotificationSettings.value = eventNotificationSettings.value.copy(enabled = enabled)
        }
        override suspend fun setEventNotificationEnabled(eventType: EventType, enabled: Boolean) {
            eventNotificationSettings.value = when (eventType) {
                EventType.PUMP_STARTED -> eventNotificationSettings.value.copy(pumpStarted = enabled)
                EventType.PUMP_STOPPED -> eventNotificationSettings.value.copy(pumpStopped = enabled)
                EventType.LIGHT_ON -> eventNotificationSettings.value.copy(lightOn = enabled)
                EventType.LIGHT_OFF -> eventNotificationSettings.value.copy(lightOff = enabled)
                EventType.HEATER_ON -> eventNotificationSettings.value.copy(heaterOn = enabled)
                EventType.HEATER_OFF -> eventNotificationSettings.value.copy(heaterOff = enabled)
                EventType.COMPRESSOR_ON -> eventNotificationSettings.value.copy(compressorOn = enabled)
                EventType.COMPRESSOR_OFF -> eventNotificationSettings.value.copy(compressorOff = enabled)
                EventType.PUMP_BLOCKED,
                EventType.UNKNOWN,
                -> eventNotificationSettings.value
            }
        }
        override suspend fun clear() = Unit
    }

    private class FakeTelemetryHistoryRepository : TelemetryHistoryRepository {
        override val samples = MutableStateFlow<List<TelemetrySample>>(emptyList())

        override suspend fun append(sample: TelemetrySample, nowMs: Long) {
            samples.value = samples.value + sample
        }
    }

    private class FakeUpdateCatalogSource : UpdateCatalogSource {
        override suspend fun load(channel: UpdateChannel): UpdateCatalogResult =
            UpdateCatalogResult.Success(
                UpdateCatalog(
                    catalogVersion = 1,
                    channel = channel.wireValue,
                    app = AppUpdateInfo(versionName = "0.5.5", versionCode = 4),
                ),
            )
    }

    private class FakeEventHistoryRepository : EventHistoryRepository {
        override val events = MutableStateFlow<List<HydroEvent>>(emptyList())
        override suspend fun save(events: List<HydroEvent>) {
            this.events.value = events
        }
    }

    private class FakeTransport : MqttTransport {
        private val _connectionLost = MutableSharedFlow<Unit>(extraBufferCapacity = 1)
        override val connectionLost: Flow<Unit> = _connectionLost
        override val messages: Flow<MqttInboundMessage> = MutableSharedFlow()
        var connectCalls = 0

        override suspend fun connect(config: TransportConfig): ConnectOutcome {
            connectCalls++
            return ConnectOutcome.Success
        }

        override suspend fun subscribe(filters: List<String>): Boolean = true
        override suspend fun disconnect() = Unit
    }
}