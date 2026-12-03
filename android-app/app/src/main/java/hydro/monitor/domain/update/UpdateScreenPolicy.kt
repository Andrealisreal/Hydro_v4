package hydro.monitor.domain.update

/** Stable updates are refreshed when the updates screen becomes visible; beta is manual-only. */
fun shouldAutoCheckWhenUpdatesScreenOpens(channel: UpdateChannel): Boolean =
    channel == UpdateChannel.STABLE