package hydro.monitor

import hydro.monitor.data.profile.ProfileRepository
import hydro.monitor.data.event.EventHistoryRepository
import hydro.monitor.data.telemetry.TelemetryHistoryRepository
import hydro.monitor.data.update.ArtifactDownloadRequest
import hydro.monitor.data.update.ArtifactDownloadResult
import hydro.monitor.data.update.ArtifactDownloader
import hydro.monitor.data.update.ControllerUpdateClient
import hydro.monitor.data.update.ControllerInfoResult
import hydro.monitor.data.update.ControllerUpdateRecoveryResult
import hydro.monitor.data.update.ControllerUpdateResult
import hydro.monitor.data.update.ControllerUpdateRecoveryStore
import hydro.monitor.domain.update.UpdateCatalogResult
import hydro.monitor.domain.update.UpdateCatalogSource
import hydro.monitor.domain.update.UpdateChannel
import hydro.monitor.domain.update.selectUpdateChannel
import hydro.monitor.domain.update.UpdateCheckStatus
import hydro.monitor.domain.update.UpdateNotificationPolicy
import hydro.monitor.domain.update.CONTROLLER_UPDATE_REBOOT_RECOVERY_TTL_MS
import hydro.monitor.domain.update.CONTROLLER_UPDATE_SESSION_RECOVERY_TTL_MS
import hydro.monitor.domain.update.ControllerUpdateFailure
import hydro.monitor.domain.update.ControllerUpdateRecoveryPhase
import hydro.monitor.domain.update.PendingControllerUpdate
import hydro.monitor.domain.update.clearControllerTransferState
import hydro.monitor.domain.connection.MqttConnectionManager
import hydro.monitor.domain.model.Availability
import hydro.monitor.domain.model.TelemetrySample
import hydro.monitor.domain.model.ConnectionState
import hydro.monitor.domain.mqtt.MqttInboundMessage
import hydro.monitor.domain.mqtt.TransportConfig
import hydro.monitor.domain.notifications.NotificationSessionGate
import hydro.monitor.domain.notifications.NotificationSpec
import hydro.monitor.domain.profile.TopicKind
import hydro.monitor.domain.profile.TopicLayout
import hydro.monitor.domain.state.HydroMonitorState
import hydro.monitor.domain.state.MqttMessageReducer
import hydro.monitor.domain.state.ReductionResult
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.Job
import kotlinx.coroutines.SupervisorJob
import kotlinx.coroutines.awaitCancellation
import kotlinx.coroutines.cancel
import kotlinx.coroutines.flow.MutableSharedFlow
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.flow.StateFlow
import kotlinx.coroutines.flow.asSharedFlow
import kotlinx.coroutines.flow.asStateFlow
import kotlinx.coroutines.flow.collect
import kotlinx.coroutines.flow.first
import kotlinx.coroutines.flow.update
import kotlinx.coroutines.launch
import java.io.File

/**
 * Application-scoped owner of the single read-only MQTT session.
 *
 * The activity and foreground service observe this object instead of creating
 * separate Paho clients. A single client ID therefore cannot evict another
 * client when the app moves between foreground and background.
 */
class HydroMonitorRuntime(
    private val profileRepository: ProfileRepository,
    private val eventHistoryRepository: EventHistoryRepository,
    private val connectionManager: MqttConnectionManager,
    private val telemetryHistoryRepository: TelemetryHistoryRepository,
    private val reducer: MqttMessageReducer = MqttMessageReducer(),
    private val updateCatalogSource: UpdateCatalogSource? = null,
    private val artifactDownloader: ArtifactDownloader? = null,
    private val controllerUpdateClientFactory: ((String) -> ControllerUpdateClient)? = null,
    private val updatesDirectory: File? = null,
    private val controllerUpdateRecoveryStore: ControllerUpdateRecoveryStore? = null,
    private val installedAppVersionCode: Int = 1,
    private val scope: CoroutineScope = CoroutineScope(SupervisorJob() + Dispatchers.IO),
) {
    private val _state = MutableStateFlow(HydroMonitorState())
    val state: StateFlow<HydroMonitorState> = _state.asStateFlow()

    private val _notifications = MutableSharedFlow<NotificationSpec>(extraBufferCapacity = 16)
    val notifications = _notifications.asSharedFlow()

    private var startJob: Job? = null
    private var updateLoadJob: Job? = null
    private var notificationGate = NotificationSessionGate()
    private val updateNotificationPolicy = UpdateNotificationPolicy()

    init {
        scope.launch {
            profileRepository.profile.collect { profile -> _state.update { it.copy(profile = profile) } }
        }
        scope.launch {
            profileRepository.passwordPresent.collect { present -> _state.update { it.copy(passwordPresent = present) } }
        }
        scope.launch {
            profileRepository.backgroundMonitoringEnabled.collect { enabled ->
                _state.update { it.copy(backgroundMonitoringEnabled = enabled) }
            }
        }
        scope.launch {
            profileRepository.autoStartEnabled.collect { enabled ->
                _state.update { it.copy(autoStartEnabled = enabled) }
            }
        }
        scope.launch {
            profileRepository.eventNotificationSettings.collect { settings ->
                _state.update { it.copy(eventNotificationSettings = settings) }
                notificationGate.setEventNotificationSettings(settings)
            }
        }
        scope.launch {
            eventHistoryRepository.events.collect { events ->
                reducer.restoreEvents(events)
                _state.update { it.copy(events = events) }
            }
        }
        scope.launch {
            telemetryHistoryRepository.samples.collect { samples ->
                _state.update { it.copy(telemetry = samples) }
            }
        }
        scope.launch {
            connectionManager.state.collect { state -> _state.update { it.copy(connectionState = state) } }
        }
        scope.launch {
            connectionManager.lastFailureState.collect { failure ->
                _state.update { it.copy(connectionFailure = failure) }
            }
        }
        scope.launch {
            connectionManager.messages.collect(::processMessage)
        }
        recoverControllerUpdate()
    }

    /** Starts the existing session, or creates it once when no session is active. */
    fun start(allowWhenBackgroundDisabled: Boolean = false) {
        if (startJob?.isActive == true || connectionManager.state.value != ConnectionState.DISCONNECTED) return
        startJob = scope.launch {
            if (!allowWhenBackgroundDisabled && !profileRepository.backgroundMonitoringEnabled.first()) return@launch
            val profile = profileRepository.profile.first()
            val password = profileRepository.loadPassword()
            if (profile == null || password == null) return@launch

            val savedEvents = eventHistoryRepository.events.first()
            reducer.restoreEvents(savedEvents)
            _state.update { it.copy(events = savedEvents) }
            reducer.resetSession()
            notificationGate = NotificationSessionGate(
                installationName = profile.deviceId,
                eventNotificationSettings = _state.value.eventNotificationSettings,
            )
            connectionManager.start(
                config = TransportConfig(
                    host = profile.host,
                    port = profile.port,
                    username = profile.username,
                    password = password,
                    clientId = profile.clientId,
                    keepAliveSeconds = profile.keepAliveSeconds,
                ),
                filters = TopicLayout.subscribeFilters(profile.rootTopic, profile.deviceId),
                scope = scope,
            )
            awaitCancellation()
        }
    }

    /** Stops the one shared session. The saved profile remains intact. */
    fun stop() {
        startJob?.cancel()
        startJob = null
        connectionManager.stop()
        reducer.resetSession()
        _state.update {
            it.copy(
                connectionState = ConnectionState.DISCONNECTED,
                availability = Availability.UNKNOWN,
                status = null,
                statusReceivedAtMs = null,
                connectionFailure = null,
            )
        }
    }

    /** Restarts after a profile change without creating a second MQTT client. */
    fun restart() {
        stop()
        start()
    }

    fun close() {
        connectionManager.stop()
        scope.cancel()
    }

    fun updateUiState(transform: (HydroMonitorState) -> HydroMonitorState) {
        _state.update(transform)
    }

    /** Проверяет выбранный канал по явному действию пользователя. */
    fun checkUpdates(channel: UpdateChannel = UpdateChannel.STABLE) {
        checkUpdates(channel, background = false)
    }

    /** Тихо проверяет stable для фонового уведомления и не переключает beta-экран. */
    fun checkStableUpdatesInBackground() {
        if (updateLoadJob?.isActive == true) return
        checkUpdates(UpdateChannel.STABLE, background = true)
    }

    private fun checkUpdates(channel: UpdateChannel, background: Boolean) {
        val source = updateCatalogSource ?: run {
            if (!background) _state.update {
                it.copy(updates = it.updates.copy(channel = channel, checkStatus = UpdateCheckStatus.ERROR))
            }
            return
        }
        if (background && _state.value.updates.channel != UpdateChannel.STABLE) {
            // Фоновый stable-опрос не должен сбрасывать выбранный пользователем beta-канал.
        } else {
            _state.update {
                it.copy(
                    updates = it.updates.copy(
                        channel = channel,
                        checkStatus = UpdateCheckStatus.CHECKING,
                        failure = null,
                    ),
                )
            }
        }
        updateLoadJob?.cancel()
        updateLoadJob = scope.launch {
            when (val result = source.load(channel)) {
                is UpdateCatalogResult.Success -> {
                    val current = _state.value
                    if (!background || current.updates.channel == channel) {
                        val updateState = current.updates.copy(
                            channel = channel,
                            checkStatus = UpdateCheckStatus.READY,
                            catalog = result.catalog,
                            failure = null,
                            lastCheckedAtMs = System.currentTimeMillis(),
                        )
                        _state.update { it.copy(updates = updateState) }
                    }
                    if (channel == UpdateChannel.STABLE || !background) updateNotificationPolicy.onCatalog(
                        catalog = result.catalog,
                        installedAppVersionCode = installedAppVersionCode,
                        installedFirmwareVersion = current.status?.firmwareVersion ?: current.status?.firmware,
                    ).forEach(_notifications::tryEmit)
                }
                is UpdateCatalogResult.Failure -> if (!background || _state.value.updates.channel == channel) {
                    _state.update {
                        it.copy(
                            updates = it.updates.copy(
                                channel = channel,
                                checkStatus = UpdateCheckStatus.ERROR,
                                failure = result.reason,
                                lastCheckedAtMs = System.currentTimeMillis(),
                            ),
                        )
                    }
                }
            }
            updateLoadJob = null
        }
    }

    /** Selects a channel without starting a network request. */
    fun selectUpdateChannel(channel: UpdateChannel) {
        _state.update { it.copy(updates = selectUpdateChannel(it.updates, channel)) }
    }

    /** Reads controller capabilities directly over the local HTTP link. */
    fun loadControllerInfo(ip: String) {
        val normalizedIp = ip.trim()
        if (normalizedIp.isBlank()) {
            _state.update { it.copy(updates = it.updates.copy(controllerFailure = hydro.monitor.domain.update.ControllerUpdateFailure.INVALID_IP)) }
            return
        }
        val client = try {
            controllerUpdateClientFactory?.invoke(normalizedIp)
        } catch (_: IllegalArgumentException) {
            null
        }
        if (client == null) {
            _state.update { it.copy(updates = it.updates.copy(controllerFailure = hydro.monitor.domain.update.ControllerUpdateFailure.INVALID_IP)) }
            return
        }
        _state.update { it.copy(updates = it.updates.copy(controllerIp = normalizedIp, controllerInfoLoading = true, controllerFailure = null)) }
        scope.launch {
            when (val result = client.info()) {
                is ControllerInfoResult.Success -> _state.update {
                    it.copy(
                        updates = it.updates
                            .clearControllerTransferState()
                            .copy(
                                controllerInfo = result.info,
                                controllerInfoLoading = false,
                                controllerFailure = null,
                            ),
                    )
                }
                is ControllerInfoResult.Failure -> _state.update {
                    it.copy(updates = it.updates.copy(controllerInfoLoading = false, controllerFailure = result.reason))
                }
            }
        }
    }

    /** Downloads the verified APK asset into internal app storage. */
    fun downloadAppUpdate() {
        val candidate = _state.value.updates.catalog?.app ?: return
        val downloader = artifactDownloader ?: return
        val url = candidate.artifactUrl ?: return
        val size = candidate.artifactSize ?: return
        val hash = candidate.artifactSha256 ?: return
        scope.launch {
            _state.update { it.copy(updates = it.updates.copy(appArtifactState = hydro.monitor.domain.update.UpdateArtifactState.DOWNLOADING)) }
            val result = downloader.download(
                ArtifactDownloadRequest(url, size, hash, candidate.artifactUrl.substringAfterLast('/')),
                onProgress = { progress ->
                    val percent = if (progress.expectedBytes > 0) {
                        ((progress.receivedBytes * 100) / progress.expectedBytes).toInt()
                    } else {
                        0
                    }
                    _state.update { it.copy(updates = it.updates.copy(appProgressPercent = percent)) }
                },
            )
            _state.update {
                it.copy(updates = it.updates.copy(
                    appArtifactState = if (result is ArtifactDownloadResult.Success) hydro.monitor.domain.update.UpdateArtifactState.READY else hydro.monitor.domain.update.UpdateArtifactState.FAILED,
                    appProgressPercent = if (result is ArtifactDownloadResult.Success) 100 else 0,
                    appArtifactName = (result as? ArtifactDownloadResult.Success)?.file?.fileName,
                ))
            }
        }
    }

    /** Starts local controller flash using the current status IP or a manual IP. */
    fun flashController(pin: String, manualIp: String? = null) {
        val candidate = _state.value.updates.catalog?.controller ?: return
        val ip = manualIp?.trim().takeUnless { it.isNullOrBlank() } ?: _state.value.status?.net?.ip
        if (ip.isNullOrBlank()) {
            _state.update { it.copy(updates = it.updates.copy(controllerFailure = hydro.monitor.domain.update.ControllerUpdateFailure.INVALID_IP)) }
            return
        }
        val client = controllerUpdateClientFactory?.invoke(ip) ?: return
        val url = candidate.artifactUrl ?: return
        val size = candidate.imageSize ?: return
        val hash = candidate.artifactSha256 ?: return
        val uploadMethod = _state.value.updates.controllerInfo?.imageUploadMethod ?: "PUT"
        scope.launch {
            _state.update {
                it.copy(
                    updates = it.updates.copy(
                        controllerIp = ip,
                        controllerArtifactState = hydro.monitor.domain.update.UpdateArtifactState.DOWNLOADING,
                        controllerProgressPercent = 0,
                        controllerFailure = null,
                    ),
                )
            }
            val artifact = File(updatesDirectory ?: return@launch, url.substringAfterLast('/'))
            if (!artifact.isFile) {
                val downloader = artifactDownloader ?: return@launch
                val downloaded = downloader.download(
                    ArtifactDownloadRequest(
                        url = url,
                        expectedSize = size,
                        expectedSha256 = hash,
                        artifactName = artifact.name,
                    ),
                    onProgress = { progress ->
                        val percent = if (progress.expectedBytes > 0) {
                            ((progress.receivedBytes * 100) / progress.expectedBytes).toInt()
                        } else {
                            0
                        }
                        _state.update { it.copy(updates = it.updates.copy(controllerProgressPercent = percent)) }
                    },
                )
                if (downloaded !is ArtifactDownloadResult.Success) {
                    _state.update { it.copy(updates = it.updates.copy(controllerArtifactState = hydro.monitor.domain.update.UpdateArtifactState.FAILED)) }
                    return@launch
                }
            }
            _state.update {
                it.copy(
                    updates = it.updates.copy(
                        controllerArtifactState = hydro.monitor.domain.update.UpdateArtifactState.UPLOADING,
                        controllerProgressPercent = 0,
                    ),
                )
            }
            val checkpoint = PendingControllerUpdate(
                phase = ControllerUpdateRecoveryPhase.SESSION_OPEN,
                host = ip,
                targetFirmwareVersion = candidate.firmwareVersion,
                targetWebVersion = candidate.webVersion,
                artifactName = artifact.name,
                artifactSha256 = hash,
                artifactSize = size,
                expiresAtEpochMs = System.currentTimeMillis() + CONTROLLER_UPDATE_SESSION_RECOVERY_TTL_MS,
            )
            val result = client.update(
                info = candidate,
                pin = pin,
                artifact = artifact,
                uploadMethod = uploadMethod,
                onProgress = { progress ->
                    val percent = if (progress.expectedBytes > 0) {
                        ((progress.receivedBytes * 100) / progress.expectedBytes).toInt()
                    } else {
                        0
                    }
                    _state.update { it.copy(updates = it.updates.copy(controllerProgressPercent = percent)) }
                },
                onSessionOpened = { sessionId ->
                    controllerUpdateRecoveryStore?.save(checkpoint.copy(sessionId = sessionId))
                },
                onSessionClosed = {
                    controllerUpdateRecoveryStore?.clear()
                },
                onCommitted = {
                    controllerUpdateRecoveryStore?.save(
                        checkpoint.waitingForReboot(
                            System.currentTimeMillis() + CONTROLLER_UPDATE_REBOOT_RECOVERY_TTL_MS,
                        ),
                    )
                },
            )
            if (result is ControllerUpdateResult.Success && result.rebootExpected) {
                when (val afterReboot = client.recover(
                    checkpoint = checkpoint.waitingForReboot(
                        System.currentTimeMillis() + CONTROLLER_UPDATE_REBOOT_RECOVERY_TTL_MS,
                    ),
                    nowEpochMs = System.currentTimeMillis(),
                )) {
                    is ControllerUpdateRecoveryResult.RebootConfirmed -> {
                        controllerUpdateRecoveryStore?.clear()
                        _state.update {
                            it.copy(
                                updates = it.updates.copy(
                                    controllerInfo = afterReboot.info,
                                    controllerFailure = null,
                                ),
                            )
                        }
                    }
                    is ControllerUpdateRecoveryResult.Failure -> {
                        if (afterReboot.reason != ControllerUpdateFailure.NETWORK &&
                            afterReboot.reason != ControllerUpdateFailure.REBOOT_TIMEOUT
                        ) {
                            controllerUpdateRecoveryStore?.clear()
                        }
                        _state.update {
                            it.copy(updates = it.updates.copy(controllerFailure = afterReboot.reason))
                        }
                    }
                    is ControllerUpdateRecoveryResult.SessionDiscarded -> {
                        controllerUpdateRecoveryStore?.clear()
                        _state.update {
                            it.copy(
                                updates = it.updates.copy(
                                    controllerInfo = afterReboot.info ?: it.updates.controllerInfo,
                                    controllerFailure = ControllerUpdateFailure.SESSION_RECOVERY_DISCARDED,
                                ),
                            )
                        }
                    }
                }
            }
            _state.update { state ->
                state.copy(updates = state.updates.copy(
                    controllerArtifactState = if (result is ControllerUpdateResult.Success && state.updates.controllerFailure == null) {
                        hydro.monitor.domain.update.UpdateArtifactState.SUCCEEDED
                    } else if (result is ControllerUpdateResult.Success &&
                        (state.updates.controllerFailure == ControllerUpdateFailure.NETWORK ||
                            state.updates.controllerFailure == ControllerUpdateFailure.REBOOT_TIMEOUT)
                    ) {
                        hydro.monitor.domain.update.UpdateArtifactState.INSTALLING
                    } else {
                        hydro.monitor.domain.update.UpdateArtifactState.FAILED
                    },
                    controllerFailure = (result as? ControllerUpdateResult.Failure)?.reason ?: state.updates.controllerFailure,
                ))
            }
        }
    }

    private fun recoverControllerUpdate() {
        val store = controllerUpdateRecoveryStore ?: return
        scope.launch {
            val checkpoint = try {
                store.load()
            } catch (_: Exception) {
                return@launch
            } ?: return@launch
            val now = System.currentTimeMillis()
            if (checkpoint.isExpired(now)) {
                store.clear()
                _state.update {
                    it.copy(updates = it.updates.copy(controllerFailure = ControllerUpdateFailure.SESSION_EXPIRED))
                }
                return@launch
            }
            val client = try {
                controllerUpdateClientFactory?.invoke(checkpoint.host)
            } catch (_: IllegalArgumentException) {
                null
            }
            if (client == null) {
                _state.update {
                    it.copy(updates = it.updates.copy(controllerFailure = ControllerUpdateFailure.INVALID_IP))
                }
                return@launch
            }
            _state.update {
                it.copy(
                    updates = it.updates.copy(
                        controllerIp = checkpoint.host,
                        controllerArtifactState = hydro.monitor.domain.update.UpdateArtifactState.INSTALLING,
                        controllerFailure = null,
                    ),
                )
            }
            when (val result = client.recover(checkpoint, now)) {
                is ControllerUpdateRecoveryResult.SessionDiscarded -> {
                    store.clear()
                    _state.update {
                        it.copy(
                            updates = it.updates.copy(
                                controllerInfo = result.info ?: it.updates.controllerInfo,
                                controllerArtifactState = hydro.monitor.domain.update.UpdateArtifactState.FAILED,
                                controllerFailure = ControllerUpdateFailure.SESSION_RECOVERY_DISCARDED,
                            ),
                        )
                    }
                }
                is ControllerUpdateRecoveryResult.RebootConfirmed -> {
                    store.clear()
                    _state.update {
                        it.copy(
                            updates = it.updates.copy(
                                controllerInfo = result.info,
                                controllerArtifactState = hydro.monitor.domain.update.UpdateArtifactState.SUCCEEDED,
                                controllerFailure = null,
                            ),
                        )
                    }
                }
                is ControllerUpdateRecoveryResult.Failure -> {
                    if (result.reason != ControllerUpdateFailure.NETWORK &&
                        result.reason != ControllerUpdateFailure.REBOOT_TIMEOUT
                    ) {
                        store.clear()
                    }
                    _state.update {
                        it.copy(
                            updates = it.updates.copy(
                                controllerArtifactState = hydro.monitor.domain.update.UpdateArtifactState.FAILED,
                                controllerFailure = result.reason,
                            ),
                        )
                    }
                }
            }
        }
    }

    private fun processMessage(message: MqttInboundMessage) {
        val profile = _state.value.profile ?: return
        when (val result = reducer.apply(profile, message)) {
            is ReductionResult.Applied -> {
                applyReducedState(result.state)
                val topicKind = TopicLayout.classify(profile.rootTopic, profile.deviceId, message.topic)
                when (topicKind) {
                    TopicKind.AVAILABILITY -> notificationGate.onAvailability(result.state.availability)
                    TopicKind.STATUS -> {
                        result.state.status?.let { status ->
                            TelemetrySample.fromStatus(status, message.receivedAtMs)?.let { sample ->
                                scope.launch { telemetryHistoryRepository.append(sample) }
                            }
                        }
                        result.state.status?.let(notificationGate::onStatus).orEmpty()
                    }
                    TopicKind.EVENT, TopicKind.OTHER -> emptyList()
                }.forEach(_notifications::tryEmit)
            }
            is ReductionResult.NewEvent -> {
                applyReducedState(result.state)
                scope.launch { eventHistoryRepository.save(result.state.events) }
                notificationGate.onEvent(result.event).forEach(_notifications::tryEmit)
            }
            is ReductionResult.Ignored -> Unit
        }
    }

    private fun applyReducedState(reducedState: HydroMonitorState) {
        _state.update {
            it.copy(
                availability = reducedState.availability,
                status = reducedState.status,
                statusReceivedAtMs = reducedState.statusReceivedAtMs,
                events = reducedState.events,
            )
        }
    }

}