package hydro.monitor.ui

import androidx.annotation.StringRes
import hydro.monitor.R
import hydro.monitor.domain.model.ConnectionState
import hydro.monitor.domain.model.Freshness
import hydro.monitor.domain.mqtt.ConnectFailure
import hydro.monitor.domain.profile.ProfileError

@StringRes
fun ProfileError.messageRes(): Int = when (this) {
    ProfileError.HOST_BLANK -> R.string.validation_host_blank
    ProfileError.PORT_OUT_OF_RANGE -> R.string.validation_port
    ProfileError.USERNAME_BLANK -> R.string.validation_username
    ProfileError.ROOT_TOPIC_INVALID -> R.string.validation_root_topic
    ProfileError.DEVICE_ID_INVALID -> R.string.validation_device_id
    ProfileError.CLIENT_ID_INVALID -> R.string.validation_client_id
    ProfileError.PASSWORD_EMPTY -> R.string.validation_password
}

@StringRes
fun ConnectionState.messageRes(): Int = when (this) {
    ConnectionState.DISCONNECTED -> R.string.connection_state_disconnected
    ConnectionState.CONNECTING -> R.string.connection_state_connecting
    ConnectionState.CONNECTED -> R.string.connection_state_connected
    ConnectionState.BACKOFF -> R.string.connection_state_backoff
    ConnectionState.ERROR -> R.string.connection_state_error
}

@StringRes
fun ConnectFailure.messageRes(): Int = when (this) {
    ConnectFailure.AUTH_FAILED -> R.string.connection_failure_auth
    ConnectFailure.TLS_ERROR -> R.string.connection_failure_tls
    ConnectFailure.TIMEOUT -> R.string.connection_failure_timeout
    ConnectFailure.UNREACHABLE -> R.string.connection_failure_unreachable
    ConnectFailure.SERVER_UNAVAILABLE -> R.string.connection_failure_server
    ConnectFailure.INVALID_CONFIG -> R.string.connection_failure_config
    ConnectFailure.TRANSPORT -> R.string.connection_failure_transport
}

@StringRes
fun Freshness.messageRes(): Int = when (this) {
    Freshness.UNKNOWN -> R.string.freshness_unknown
    Freshness.FRESH -> R.string.freshness_fresh
    Freshness.AGING -> R.string.freshness_aging
    Freshness.STALE -> R.string.freshness_stale
}