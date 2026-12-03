package hydro.monitor.domain.connection

/** Action required after changing the background-monitoring switch. */
enum class BackgroundMonitoringAction {
    KEEP_FOREGROUND_RUNTIME,
    START_BACKGROUND_SERVICE,
}

/** Pure transition rule for the background-monitoring setting. */
object BackgroundMonitoringPolicy {
    fun action(enabled: Boolean): BackgroundMonitoringAction =
        if (enabled) {
            BackgroundMonitoringAction.START_BACKGROUND_SERVICE
        } else {
            BackgroundMonitoringAction.KEEP_FOREGROUND_RUNTIME
        }
}