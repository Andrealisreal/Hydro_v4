package hydro.monitor.service

import android.app.Notification
import android.app.NotificationChannel
import android.app.NotificationManager
import android.app.PendingIntent
import android.app.Service
import android.content.Context
import android.content.Intent
import android.content.pm.ServiceInfo
import android.os.Binder
import android.os.IBinder
import hydro.monitor.HydroApplication
import hydro.monitor.HydroMonitorRuntime
import hydro.monitor.MainActivity
import hydro.monitor.R
import hydro.monitor.domain.model.ConnectionState
import hydro.monitor.domain.notifications.NotificationSpec
import hydro.monitor.domain.notifications.NotificationDestination
import kotlinx.coroutines.delay
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.SupervisorJob
import kotlinx.coroutines.cancel
import kotlinx.coroutines.flow.collect
import kotlinx.coroutines.launch
import kotlinx.coroutines.isActive

/** Foreground wrapper around the application-scoped, read-only MQTT runtime. */
class HydroMqttService : Service() {
    private val serviceScope = CoroutineScope(SupervisorJob() + Dispatchers.Main.immediate)
    private val localBinder = LocalBinder()
    private lateinit var runtime: HydroMonitorRuntime
    private lateinit var notificationManager: NotificationManager
    private var nextNotificationId = FIRST_EVENT_NOTIFICATION_ID

    inner class LocalBinder : Binder() {
        fun runtime(): HydroMonitorRuntime = runtime
    }

    override fun onCreate() {
        super.onCreate()
        runtime = (application as HydroApplication).runtime
        notificationManager = getSystemService(NotificationManager::class.java)
        createNotificationChannels()
        startForeground(
            ONGOING_NOTIFICATION_ID,
            connectionNotification(getString(R.string.service_connecting)),
            ServiceInfo.FOREGROUND_SERVICE_TYPE_CONNECTED_DEVICE,
        )
        serviceScope.launch {
            runtime.state.collect { state ->
                if (!state.backgroundMonitoringEnabled) {
                    stopForeground(STOP_FOREGROUND_REMOVE)
                    stopSelf()
                    return@collect
                }
                notificationManager.notify(
                    ONGOING_NOTIFICATION_ID,
                    connectionNotification(connectionStateText(state.connectionState)),
                )
            }
        }
        serviceScope.launch {
            runtime.notifications.collect(::postNotification)
        }
        serviceScope.launch {
            while (isActive) {
                runtime.checkStableUpdatesInBackground()
                delay(AUTOMATIC_UPDATE_CHECK_INTERVAL_MS)
            }
        }
    }

    override fun onStartCommand(intent: Intent?, flags: Int, startId: Int): Int {
        if (!runtime.state.value.backgroundMonitoringEnabled) {
            stopForeground(STOP_FOREGROUND_REMOVE)
            stopSelf(startId)
            return START_NOT_STICKY
        }
        runtime.start()
        return START_STICKY
    }

    override fun onBind(intent: Intent?): IBinder = localBinder

    override fun onDestroy() {
        serviceScope.cancel()
        super.onDestroy()
    }

    private fun postNotification(spec: NotificationSpec) {
        val notification = Notification.Builder(this, spec.channel.id)
            .setSmallIcon(R.drawable.ic_stat_hydro)
            .setContentTitle(spec.title)
            .setContentText(spec.text)
            .setAutoCancel(true)
            .setContentIntent(mainActivityPendingIntent(spec.destination))
            .build()
        notificationManager.notify(nextNotificationId++, notification)
    }

    private fun connectionNotification(text: String): Notification =
        Notification.Builder(this, CHANNEL_CONNECTION)
            .setSmallIcon(R.drawable.ic_stat_hydro)
            .setContentTitle(getString(R.string.app_name))
            .setContentText(text)
            .setOngoing(true)
            .setContentIntent(mainActivityPendingIntent(NotificationDestination.MONITOR))
            .build()

    private fun mainActivityPendingIntent(destination: NotificationDestination): PendingIntent = PendingIntent.getActivity(
        this,
        if (destination == NotificationDestination.UPDATES) UPDATE_NOTIFICATION_REQUEST_CODE else MONITOR_NOTIFICATION_REQUEST_CODE,
        Intent(this, MainActivity::class.java).putExtra(
            MainActivity.EXTRA_NOTIFICATION_DESTINATION,
            destination.name,
        ).addFlags(Intent.FLAG_ACTIVITY_CLEAR_TOP or Intent.FLAG_ACTIVITY_SINGLE_TOP),
        PendingIntent.FLAG_UPDATE_CURRENT or PendingIntent.FLAG_IMMUTABLE,
    )

    private fun createNotificationChannels() {
        notificationManager.createNotificationChannels(
            listOf(
                NotificationChannel(CHANNEL_CONNECTION, getString(R.string.channel_connection), NotificationManager.IMPORTANCE_LOW),
                NotificationChannel(CHANNEL_WATERING, getString(R.string.channel_watering), NotificationManager.IMPORTANCE_DEFAULT),
                NotificationChannel(CHANNEL_SAFETY, getString(R.string.channel_safety), NotificationManager.IMPORTANCE_HIGH),
                NotificationChannel(CHANNEL_DIAGNOSTICS, getString(R.string.channel_diagnostics), NotificationManager.IMPORTANCE_DEFAULT),
                NotificationChannel(CHANNEL_UPDATES, getString(R.string.channel_updates), NotificationManager.IMPORTANCE_DEFAULT),
            ),
        )
    }

    private fun connectionStateText(state: ConnectionState): String = when (state) {
        ConnectionState.DISCONNECTED -> getString(R.string.service_disconnected)
        ConnectionState.CONNECTING -> getString(R.string.service_connecting)
        ConnectionState.CONNECTED -> getString(R.string.service_connected)
        ConnectionState.BACKOFF -> getString(R.string.service_backoff)
        ConnectionState.ERROR -> getString(R.string.service_error)
    }

    companion object {
        const val ACTION_START = "hydro.monitor.service.START"
        const val CHANNEL_CONNECTION = "hydro_connection"
        const val CHANNEL_WATERING = "hydro_watering"
        const val CHANNEL_SAFETY = "hydro_safety"
        const val CHANNEL_DIAGNOSTICS = "hydro_diagnostics"
        const val CHANNEL_UPDATES = "hydro_updates"
        const val ONGOING_NOTIFICATION_ID = 1
        const val FIRST_EVENT_NOTIFICATION_ID = 100
        const val MONITOR_NOTIFICATION_REQUEST_CODE = 10
        const val UPDATE_NOTIFICATION_REQUEST_CODE = 11
        const val AUTOMATIC_UPDATE_CHECK_INTERVAL_MS = 5 * 60 * 1000L

        fun start(context: Context) {
            context.startForegroundService(Intent(context, HydroMqttService::class.java).setAction(ACTION_START))
        }

        fun stop(context: Context) {
            context.stopService(Intent(context, HydroMqttService::class.java))
        }
    }
}