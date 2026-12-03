package hydro.monitor.domain.connection

/** Pure gate for starting the background monitor from an app or boot event. */
object BackgroundStartPolicy {
    fun shouldStart(
        hasProfile: Boolean,
        passwordPresent: Boolean,
        backgroundMonitoringEnabled: Boolean,
        autoStartEnabled: Boolean,
        notificationPermissionGranted: Boolean,
    ): Boolean =
        hasProfile &&
            passwordPresent &&
            backgroundMonitoringEnabled &&
            autoStartEnabled &&
            notificationPermissionGranted
}