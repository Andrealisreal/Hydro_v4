package hydro.monitor.domain.notifications

import hydro.monitor.domain.model.HydroEvent
import kotlin.test.Test
import kotlin.test.assertEquals
import kotlin.test.assertNull
import kotlin.test.assertTrue

class NotificationPolicyTest {

    private val policy = NotificationPolicy()
    private val context = NotificationContext()

    private fun event(type: String, reason: String? = null): HydroEvent = HydroEvent(
        schemaVersion = 1,
        eventId = 1,
        deviceId = "hydro-01",
        type = type,
        reason = reason,
    )

    @Test
    fun `pump_started produces watering notification`() {
        val spec = policy.decide(event("pump_started"), context)!!
        assertEquals(NotificationChannel.WATERING, spec.channel)
        assertEquals("Полив начался", spec.title)
        assertEquals("Насос включён", spec.text)
    }

    @Test
    fun `pump_stopped produces notification by default`() {
        val spec = policy.decide(event("pump_stopped"), context)!!
        assertEquals(NotificationChannel.WATERING, spec.channel)
        assertEquals("Полив завершён", spec.title)
    }

    @Test
    fun `pump_stopped is suppressed when user disabled the individual toggle`() {
        val muted = NotificationContext(
            eventNotificationSettings = EventNotificationSettings(pumpStopped = false),
        )
        assertNull(policy.decide(event("pump_stopped"), muted))
    }

    @Test
    fun `pump_blocked produces safety notification with localized reason`() {
        val spec = policy.decide(event("pump_blocked", reason = "critical_i2c"), context)!!
        assertEquals(NotificationChannel.SAFETY, spec.channel)
        assertEquals("Полив не выполнен", spec.title)
        assertTrue(spec.text.contains("модуль I2C"))
    }

    @Test
    fun `unknown event type produces nothing`() {
        assertNull(policy.decide(event("fan_phase_changed"), context))
    }

    @Test
    fun `load events produce short diagnostics notifications`() {
        val light = policy.decide(event("light_on"), context)!!
        assertEquals(NotificationChannel.DIAGNOSTICS, light.channel)
        assertEquals("Освещение включено", light.title)
        val compressor = policy.decide(event("compressor_off"), context)!!
        assertEquals("Компрессор выключен", compressor.title)
    }

    @Test
    fun `event toggle suppresses ordinary load events but keeps blocked watering`() {
        val muted = NotificationContext(eventNotificationSettings = EventNotificationSettings(enabled = false))
        assertNull(policy.decide(event("light_on"), muted))
        assertEquals(NotificationChannel.SAFETY, policy.decide(event("pump_blocked", "critical_i2c"), muted)?.channel)
    }

    @Test
    fun `individual switch suppresses only its own ordinary event`() {
        val muted = NotificationContext(
            eventNotificationSettings = EventNotificationSettings(lightOn = false),
        )
        assertNull(policy.decide(event("light_on"), muted))
        assertEquals(NotificationChannel.DIAGNOSTICS, policy.decide(event("light_off"), muted)?.channel)
        assertEquals(NotificationChannel.DIAGNOSTICS, policy.decide(event("heater_on"), muted)?.channel)
    }

    @Test
    fun `first message after connect is suppressed`() {
        val suppressed = NotificationContext(isFirstMessageAfterConnect = true)
        assertNull(policy.decide(event("pump_started"), suppressed))
        assertNull(policy.decide(event("pump_blocked", reason = "critical_i2c"), suppressed))
        assertNull(policy.decideAlarm(AlarmType.LOW_LEVEL_LATCHED, active = true, suppressed))
    }

    @Test
    fun `installation name is prepended when configured`() {
        val named = NotificationContext(installationName = "Гроутент")
        val spec = policy.decide(event("pump_started"), named)!!
        assertEquals("Гроутент: насос включён", spec.text)
    }

    @Test
    fun `low level latch alarm produces safety notification`() {
        val spec = policy.decideAlarm(AlarmType.LOW_LEVEL_LATCHED, active = true, context)!!
        assertEquals(NotificationChannel.SAFETY, spec.channel)
        assertEquals("Авария: низкий уровень жидкости", spec.title)
    }

    @Test
    fun `critical i2c activation and recovery produce notifications`() {
        val activation = policy.decideAlarm(AlarmType.CRITICAL_I2C, active = true, context)!!
        assertEquals(NotificationChannel.SAFETY, activation.channel)

        val recovery = policy.decideAlarm(AlarmType.CRITICAL_I2C, active = false, context)!!
        assertEquals(NotificationChannel.DIAGNOSTICS, recovery.channel)
        assertEquals("Модуль I2C восстановлен", recovery.title)
    }

    @Test
    fun `low level recovery produces nothing`() {
        assertNull(policy.decideAlarm(AlarmType.LOW_LEVEL_LATCHED, active = false, context))
    }

    @Test
    fun `offline produces connection notification only after being online`() {
        assertNull(policy.decideOffline(wasOnline = false))
        val spec = policy.decideOffline(wasOnline = true)!!
        assertEquals(NotificationChannel.CONNECTION, spec.channel)
        assertEquals("Связь с установкой потеряна", spec.title)
    }
}