package hydro.monitor

import androidx.lifecycle.ViewModel
import androidx.lifecycle.ViewModelProvider
import androidx.lifecycle.viewModelScope
import hydro.monitor.data.profile.ProfileRepository
import hydro.monitor.data.profile.ProfileRepositoryFactory
import hydro.monitor.domain.model.Availability
import hydro.monitor.domain.model.ConnectionState
import hydro.monitor.domain.model.EventType
import hydro.monitor.domain.profile.ConnectionProfile
import hydro.monitor.domain.profile.ProfileError
import hydro.monitor.domain.profile.ProfileValidation
import hydro.monitor.domain.profile.ProfileValidator
import hydro.monitor.domain.state.HydroMonitorState
import hydro.monitor.domain.state.MonitorMessage
import hydro.monitor.domain.update.UpdateChannel
import kotlinx.coroutines.flow.StateFlow
import kotlinx.coroutines.flow.first
import kotlinx.coroutines.launch

/** UI facade over the application-scoped single MQTT runtime. */
class HydroMonitorViewModel(
    private val profileRepository: ProfileRepository,
    private val runtime: HydroMonitorRuntime,
) : ViewModel() {
    val state: StateFlow<HydroMonitorState> = runtime.state

    init {
        runtime.start(allowWhenBackgroundDisabled = true)
    }

    /** Saves a validated profile and restarts the shared read-only session. */
    fun saveAndConnect(profile: ConnectionProfile, password: String) {
        viewModelScope.launch {
            val passwordProvided = password.isNotBlank() || profileRepository.passwordPresent.first()
            when (val validation = ProfileValidator.validate(profile, passwordProvided)) {
                ProfileValidation.Valid -> {
                    runtime.stop()
                    try {
                        profileRepository.save(profile, password.takeIf { it.isNotBlank() })
                    } catch (cancelled: kotlinx.coroutines.CancellationException) {
                        throw cancelled
                    } catch (_: Exception) {
                        runtime.updateUiState { it.copy(message = MonitorMessage.CREDENTIAL_STORAGE_ERROR) }
                        return@launch
                    }
                    if (profileRepository.loadPassword() == null) {
                        runtime.updateUiState {
                            it.copy(
                                validationErrors = setOf(ProfileError.PASSWORD_EMPTY),
                                message = MonitorMessage.PASSWORD_UNAVAILABLE,
                            )
                        }
                        return@launch
                    }
                    runtime.updateUiState {
                        it.copy(
                            profile = profile,
                            validationErrors = emptySet(),
                            message = MonitorMessage.PROFILE_SAVED,
                            availability = Availability.UNKNOWN,
                            connectionState = ConnectionState.DISCONNECTED,
                        )
                    }
                    runtime.start(allowWhenBackgroundDisabled = true)
                }
                is ProfileValidation.Invalid -> runtime.updateUiState {
                    it.copy(validationErrors = validation.errors, message = null)
                }
            }
        }
    }

    fun disconnect() = runtime.stop()

    fun checkUpdates(channel: UpdateChannel) = runtime.checkUpdates(channel)

    fun selectUpdateChannel(channel: UpdateChannel) = runtime.selectUpdateChannel(channel)

    fun loadControllerInfo(ip: String) = runtime.loadControllerInfo(ip)

    fun downloadAppUpdate() = runtime.downloadAppUpdate()

    fun flashController(pin: String, manualIp: String?) = runtime.flashController(pin, manualIp)

    fun setBackgroundMonitoringEnabled(enabled: Boolean) {
        viewModelScope.launch {
            profileRepository.setBackgroundMonitoringEnabled(enabled)
            // Changing the service preference never stops or restarts the shared
            // runtime. The visible activity keeps using the current MQTT session.
        }
    }

    fun setAutoStartEnabled(enabled: Boolean) {
        viewModelScope.launch { profileRepository.setAutoStartEnabled(enabled) }
    }

    fun setEventNotificationsEnabled(enabled: Boolean) {
        viewModelScope.launch { profileRepository.setEventNotificationsEnabled(enabled) }
    }

    fun setEventNotificationEnabled(eventType: EventType, enabled: Boolean) {
        viewModelScope.launch { profileRepository.setEventNotificationEnabled(eventType, enabled) }
    }

    override fun onCleared() {
        // The application runtime must survive activity recreation and is closed
        // only when the application process itself is destroyed.
        super.onCleared()
    }

    companion object {
        fun factory(application: HydroApplication): ViewModelProvider.Factory =
            object : ViewModelProvider.Factory {
                @Suppress("UNCHECKED_CAST")
                override fun <T : ViewModel> create(modelClass: Class<T>): T =
                    HydroMonitorViewModel(
                        profileRepository = ProfileRepositoryFactory.create(application),
                        runtime = application.runtime,
                    ) as T
            }
    }
}