package hydro.monitor.mqtt

import hydro.monitor.domain.mqtt.ConnectFailure
import org.eclipse.paho.client.mqttv3.MqttException
import org.eclipse.paho.client.mqttv3.MqttSecurityException
import java.net.ConnectException
import java.net.NoRouteToHostException
import java.net.SocketTimeoutException
import java.net.UnknownHostException
import javax.net.ssl.SSLException

/**
 * Maps Paho connect failures to stable [ConnectFailure] codes. Pure and
 * unit-tested on the JVM: Paho is a plain JVM library with no Android types.
 */
internal object PahoFailureClassifier {

    fun classify(error: Throwable?): ConnectFailure {
        if (error == null) return ConnectFailure.TRANSPORT
        if (error is MqttSecurityException) return ConnectFailure.AUTH_FAILED
        if (error is MqttException) {
            when (error.reasonCode) {
                RC_FAILED_AUTHENTICATION, RC_NOT_AUTHORIZED -> return ConnectFailure.AUTH_FAILED
                RC_BROKER_UNAVAILABLE, RC_SERVER_CONNECT_ERROR -> return ConnectFailure.SERVER_UNAVAILABLE
                RC_INVALID_CLIENT_ID, RC_INVALID_PROTOCOL_VERSION -> return ConnectFailure.INVALID_CONFIG
                RC_CLIENT_TIMEOUT -> return ConnectFailure.TIMEOUT
                RC_SSL_CONFIG_ERROR -> return ConnectFailure.TLS_ERROR
            }
        }
        return classifyCauseChain(error)
    }

    /** Falls back to cause-chain inspection for wrapped SSL/IO errors. */
    private fun classifyCauseChain(error: Throwable): ConnectFailure {
        var current: Throwable? = error
        while (current != null) {
            when {
                current is SSLException -> return ConnectFailure.TLS_ERROR
                current is SocketTimeoutException -> return ConnectFailure.TIMEOUT
                current is ConnectException ||
                    current is UnknownHostException ||
                    current is NoRouteToHostException -> return ConnectFailure.UNREACHABLE
            }
            current = current.cause
        }
        return ConnectFailure.TRANSPORT
    }

    private val RC_FAILED_AUTHENTICATION = MqttException.REASON_CODE_FAILED_AUTHENTICATION.toInt()
    private val RC_NOT_AUTHORIZED = MqttException.REASON_CODE_NOT_AUTHORIZED.toInt()
    private val RC_BROKER_UNAVAILABLE = MqttException.REASON_CODE_BROKER_UNAVAILABLE.toInt()
    private val RC_SERVER_CONNECT_ERROR = MqttException.REASON_CODE_SERVER_CONNECT_ERROR.toInt()
    private val RC_INVALID_CLIENT_ID = MqttException.REASON_CODE_INVALID_CLIENT_ID.toInt()
    private val RC_INVALID_PROTOCOL_VERSION = MqttException.REASON_CODE_INVALID_PROTOCOL_VERSION.toInt()
    private val RC_CLIENT_TIMEOUT = MqttException.REASON_CODE_CLIENT_TIMEOUT.toInt()
    private val RC_SSL_CONFIG_ERROR = MqttException.REASON_CODE_SSL_CONFIG_ERROR.toInt()
}