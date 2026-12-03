package hydro.monitor.mqtt

import hydro.monitor.domain.mqtt.ConnectFailure
import java.net.ConnectException
import java.net.NoRouteToHostException
import java.net.SocketTimeoutException
import java.net.UnknownHostException
import javax.net.ssl.SSLHandshakeException
import org.eclipse.paho.client.mqttv3.MqttException
import org.eclipse.paho.client.mqttv3.MqttSecurityException
import kotlin.test.Test
import kotlin.test.assertEquals

class PahoFailureClassifierTest {

    @Test
    fun `null maps to transport`() {
        assertEquals(ConnectFailure.TRANSPORT, PahoFailureClassifier.classify(null))
    }

    @Test
    fun `security exception maps to auth failed`() {
        assertEquals(ConnectFailure.AUTH_FAILED, PahoFailureClassifier.classify(MqttSecurityException(Throwable("bad credentials"))))
        assertEquals(ConnectFailure.AUTH_FAILED, PahoFailureClassifier.classify(MqttSecurityException(Throwable("boom"))))
    }

    @Test
    fun `authentication reason codes map to auth failed`() {
        assertEquals(
            ConnectFailure.AUTH_FAILED,
            PahoFailureClassifier.classify(MqttException(MqttException.REASON_CODE_FAILED_AUTHENTICATION.toInt())),
        )
        assertEquals(
            ConnectFailure.AUTH_FAILED,
            PahoFailureClassifier.classify(MqttException(MqttException.REASON_CODE_NOT_AUTHORIZED.toInt())),
        )
    }

    @Test
    fun `broker unavailable reason codes map to server unavailable`() {
        assertEquals(
            ConnectFailure.SERVER_UNAVAILABLE,
            PahoFailureClassifier.classify(MqttException(MqttException.REASON_CODE_BROKER_UNAVAILABLE.toInt())),
        )
        assertEquals(
            ConnectFailure.SERVER_UNAVAILABLE,
            PahoFailureClassifier.classify(MqttException(MqttException.REASON_CODE_SERVER_CONNECT_ERROR.toInt())),
        )
    }

    @Test
    fun `invalid client id and protocol map to invalid config`() {
        assertEquals(
            ConnectFailure.INVALID_CONFIG,
            PahoFailureClassifier.classify(MqttException(MqttException.REASON_CODE_INVALID_CLIENT_ID.toInt())),
        )
        assertEquals(
            ConnectFailure.INVALID_CONFIG,
            PahoFailureClassifier.classify(MqttException(MqttException.REASON_CODE_INVALID_PROTOCOL_VERSION.toInt())),
        )
    }

    @Test
    fun `timeout and ssl config map directly`() {
        assertEquals(
            ConnectFailure.TIMEOUT,
            PahoFailureClassifier.classify(MqttException(MqttException.REASON_CODE_CLIENT_TIMEOUT.toInt())),
        )
        assertEquals(
            ConnectFailure.TLS_ERROR,
            PahoFailureClassifier.classify(MqttException(MqttException.REASON_CODE_SSL_CONFIG_ERROR.toInt())),
        )
    }

    @Test
    fun `wrapped ssl exception maps to tls error`() {
        val wrapped = MqttException(SSLHandshakeException("CertPathValidatorException: chain not verified"))
        assertEquals(ConnectFailure.TLS_ERROR, PahoFailureClassifier.classify(wrapped))
    }

    @Test
    fun `wrapped network exceptions map to reachability categories`() {
        assertEquals(ConnectFailure.UNREACHABLE, PahoFailureClassifier.classify(MqttException(UnknownHostException("m6.wqtt.ru"))))
        assertEquals(ConnectFailure.UNREACHABLE, PahoFailureClassifier.classify(MqttException(ConnectException("Connection refused"))))
        assertEquals(ConnectFailure.UNREACHABLE, PahoFailureClassifier.classify(MqttException(NoRouteToHostException())))
        assertEquals(ConnectFailure.TIMEOUT, PahoFailureClassifier.classify(MqttException(SocketTimeoutException())))
    }

    @Test
    fun `unknown error maps to transport`() {
        assertEquals(ConnectFailure.TRANSPORT, PahoFailureClassifier.classify(RuntimeException("boom")))
    }
}