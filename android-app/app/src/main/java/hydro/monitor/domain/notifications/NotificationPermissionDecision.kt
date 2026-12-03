package hydro.monitor.domain.notifications

/**
 * Keeps the foreground-service start decision independent from Android UI
 * callbacks so both permission outcomes are deterministic and testable.
 */
object NotificationPermissionDecision {
    /** Returns whether the MQTT foreground service may start after the callback. */
    fun shouldStartService(notificationPermissionGranted: Boolean): Boolean =
        notificationPermissionGranted
}