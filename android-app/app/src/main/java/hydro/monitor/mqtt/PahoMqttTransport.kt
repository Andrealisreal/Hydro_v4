package hydro.monitor.mqtt

import hydro.monitor.domain.mqtt.ConnectOutcome
import hydro.monitor.domain.mqtt.MqttInboundMessage
import hydro.monitor.domain.mqtt.TransportConfig
import kotlin.coroutines.resume
import kotlinx.coroutines.CoroutineDispatcher
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.flow.Flow
import kotlinx.coroutines.flow.MutableSharedFlow
import kotlinx.coroutines.flow.asSharedFlow
import kotlinx.coroutines.suspendCancellableCoroutine
import kotlinx.coroutines.withContext
import org.eclipse.paho.client.mqttv3.IMqttActionListener
import org.eclipse.paho.client.mqttv3.IMqttDeliveryToken
import org.eclipse.paho.client.mqttv3.IMqttToken
import org.eclipse.paho.client.mqttv3.MqttAsyncClient
import org.eclipse.paho.client.mqttv3.MqttCallback
import org.eclipse.paho.client.mqttv3.MqttConnectOptions
import org.eclipse.paho.client.mqttv3.MqttMessage
import org.eclipse.paho.client.mqttv3.persist.MemoryPersistence
import javax.net.ssl.SSLSocketFactory

/** Paho MQTT 3.1.1 adapter with TLS and stale-client callback protection. */
class PahoMqttTransport(
    private val clock: () -> Long = System::currentTimeMillis,
    private val ioDispatcher: CoroutineDispatcher = Dispatchers.IO,
) : MqttTransport {
    private var client: MqttAsyncClient? = null

    private val _messages = MutableSharedFlow<MqttInboundMessage>(extraBufferCapacity = BUFFER_CAPACITY)
    override val messages: Flow<MqttInboundMessage> = _messages.asSharedFlow()

    private val _connectionLost = MutableSharedFlow<Unit>(extraBufferCapacity = 1)
    override val connectionLost: Flow<Unit> = _connectionLost.asSharedFlow()

    override suspend fun connect(config: TransportConfig): ConnectOutcome = withContext(ioDispatcher) {
        closeCurrentClient()
        val newClient = try {
            createClient(config)
        } catch (exception: Exception) {
            return@withContext ConnectOutcome.Failure(
                PahoFailureClassifier.classify(exception),
                exception.message.orEmpty(),
            )
        }
        client = newClient
        val outcome = try {
            suspendCancellableCoroutine<ConnectOutcome> { continuation ->
                try {
                    newClient.connect(
                        connectOptions(config),
                        null,
                        object : IMqttActionListener {
                            override fun onSuccess(asyncActionToken: IMqttToken?) {
                                if (continuation.isActive) continuation.resume(ConnectOutcome.Success)
                            }

                            override fun onFailure(asyncActionToken: IMqttToken?, exception: Throwable?) {
                                if (continuation.isActive) {
                                    continuation.resume(
                                        ConnectOutcome.Failure(
                                            PahoFailureClassifier.classify(exception),
                                            exception?.message.orEmpty(),
                                        ),
                                    )
                                }
                            }
                        },
                    )
                } catch (exception: Exception) {
                    if (continuation.isActive) {
                        continuation.resume(
                            ConnectOutcome.Failure(
                                PahoFailureClassifier.classify(exception),
                                exception.message.orEmpty(),
                            ),
                        )
                    }
                }
                continuation.invokeOnCancellation { runCatching { newClient.disconnect() } }
            }
        } catch (exception: Exception) {
            ConnectOutcome.Failure(PahoFailureClassifier.classify(exception), exception.message.orEmpty())
        }
        if (outcome is ConnectOutcome.Failure) {
            closeClient(newClient)
            if (client === newClient) client = null
        }
        outcome
    }

    override suspend fun subscribe(filters: List<String>): Boolean = withContext(ioDispatcher) {
        val active = client ?: return@withContext false
        if (filters.isEmpty()) return@withContext true
        try {
            suspendCancellableCoroutine { continuation ->
                try {
                    active.subscribe(
                        filters.toTypedArray(),
                        IntArray(filters.size) { QOS_ONE },
                        null,
                        object : IMqttActionListener {
                            override fun onSuccess(asyncActionToken: IMqttToken?) {
                                if (continuation.isActive) continuation.resume(true)
                            }

                            override fun onFailure(asyncActionToken: IMqttToken?, exception: Throwable?) {
                                if (continuation.isActive) continuation.resume(false)
                            }
                        },
                    )
                } catch (_: Exception) {
                    if (continuation.isActive) continuation.resume(false)
                }
            }
        } catch (_: Exception) {
            false
        }
    }

    override suspend fun disconnect() {
        closeCurrentClient()
    }

    private suspend fun closeCurrentClient() {
        val active = client ?: return
        client = null
        closeClient(active)
    }

    private suspend fun closeClient(active: MqttAsyncClient) = withContext(ioDispatcher) {
        runCatching {
            suspendCancellableCoroutine<Unit> { continuation ->
                try {
                    active.disconnect(
                        QUIESCE_TIMEOUT_MS,
                        null,
                        object : IMqttActionListener {
                            override fun onSuccess(asyncActionToken: IMqttToken?) {
                                if (continuation.isActive) continuation.resume(Unit)
                            }

                            override fun onFailure(asyncActionToken: IMqttToken?, exception: Throwable?) {
                                if (continuation.isActive) continuation.resume(Unit)
                            }
                        },
                    )
                } catch (_: Exception) {
                    if (continuation.isActive) continuation.resume(Unit)
                }
            }
        }
        runCatching { active.close() }
    }

    private fun createClient(config: TransportConfig): MqttAsyncClient {
        val newClient = MqttAsyncClient(
            "ssl://${config.host}:${config.port}",
            config.clientId,
            MemoryPersistence(),
        )
        newClient.setCallback(
            object : MqttCallback {
                override fun connectionLost(cause: Throwable?) {
                    if (client === newClient) _connectionLost.tryEmit(Unit)
                }

                override fun messageArrived(topic: String, message: MqttMessage) {
                    if (client === newClient) {
                        _messages.tryEmit(MqttInboundMessage(topic, String(message.payload, Charsets.UTF_8), clock()))
                    }
                }

                override fun deliveryComplete(token: IMqttDeliveryToken?) = Unit
            },
        )
        return newClient
    }

    private fun connectOptions(config: TransportConfig): MqttConnectOptions = MqttConnectOptions().apply {
        userName = config.username
        password = config.password.toCharArray()
        keepAliveInterval = config.keepAliveSeconds
        connectionTimeout = CONNECT_TIMEOUT_SECONDS
        // Stable client id + persistent MQTT session lets the broker queue QoS 1
        // events while Android is offline. The reducer still deduplicates event_id.
        isCleanSession = false
        isAutomaticReconnect = false
        socketFactory = SSLSocketFactory.getDefault()
        isHttpsHostnameVerificationEnabled = true
    }

    private companion object {
        const val BUFFER_CAPACITY = 64
        const val QOS_ONE = 1
        const val QUIESCE_TIMEOUT_MS = 1_000L
        const val CONNECT_TIMEOUT_SECONDS = 30
    }
}