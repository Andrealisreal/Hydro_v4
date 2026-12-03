package hydro.monitor.domain.profile

import hydro.monitor.domain.profile.ProfileError.CLIENT_ID_INVALID
import hydro.monitor.domain.profile.ProfileError.DEVICE_ID_INVALID
import hydro.monitor.domain.profile.ProfileError.HOST_BLANK
import hydro.monitor.domain.profile.ProfileError.PASSWORD_EMPTY
import hydro.monitor.domain.profile.ProfileError.PORT_OUT_OF_RANGE
import hydro.monitor.domain.profile.ProfileError.ROOT_TOPIC_INVALID
import hydro.monitor.domain.profile.ProfileError.USERNAME_BLANK
import kotlin.test.Test
import kotlin.test.assertEquals
import kotlin.test.assertIs
import kotlin.test.assertTrue

class ProfileValidatorTest {

    private fun profile(
        host: String = "m6.wqtt.ru",
        port: Int = 21189,
        username: String = "hydro",
        rootTopic: String = "hydro",
        deviceId: String = "dev-01",
        clientId: String = "hydro-android-t1st0001",
    ) = ConnectionProfile(host, port, username, rootTopic, deviceId, clientId)

    @Test
    fun `valid profile with password passes`() {
        val result = ProfileValidator.validate(profile(), passwordProvided = true)
        assertIs<ProfileValidation.Valid>(result)
    }

    @Test
    fun `missing password is reported`() {
        val result = ProfileValidator.validate(profile(), passwordProvided = false)
        assertIs<ProfileValidation.Invalid>(result)
        assertEquals(setOf(PASSWORD_EMPTY), result.errors)
    }

    @Test
    fun `blank host is reported`() {
        val result = ProfileValidator.validate(profile(host = "   "), passwordProvided = true)
        assertIs<ProfileValidation.Invalid>(result)
        assertTrue(HOST_BLANK in result.errors)
    }

    @Test
    fun `port out of range is reported`() {
        assertEquals(setOf(PORT_OUT_OF_RANGE), invalidErrors(profile(port = 0)))
        assertEquals(setOf(PORT_OUT_OF_RANGE), invalidErrors(profile(port = 65536)))
    }

    @Test
    fun `invalid root topic is reported`() {
        assertEquals(setOf(ROOT_TOPIC_INVALID), invalidErrors(profile(rootTopic = "hydro/+")))
        assertEquals(setOf(ROOT_TOPIC_INVALID), invalidErrors(profile(rootTopic = "hydro/#")))
        assertEquals(setOf(ROOT_TOPIC_INVALID), invalidErrors(profile(rootTopic = "hydro//dev")))
        assertEquals(setOf(ROOT_TOPIC_INVALID), invalidErrors(profile(rootTopic = "  ")))
        assertIs<ProfileValidation.Valid>(ProfileValidator.validate(profile(rootTopic = "hydro/домашний"), true))
    }

    @Test
    fun `invalid device id is reported`() {
        assertEquals(setOf(DEVICE_ID_INVALID), invalidErrors(profile(deviceId = "dev/01")))
        assertEquals(setOf(DEVICE_ID_INVALID), invalidErrors(profile(deviceId = "")))
    }

    @Test
    fun `invalid client id is reported`() {
        assertEquals(setOf(CLIENT_ID_INVALID), invalidErrors(profile(clientId = "with space")))
        assertEquals(setOf(CLIENT_ID_INVALID), invalidErrors(profile(clientId = "x".repeat(65))))
        assertEquals(setOf(CLIENT_ID_INVALID), invalidErrors(profile(clientId = "")))
    }

    @Test
    fun `all errors are collected at once`() {
        val broken = ConnectionProfile("", 0, "", "#", "a/b", "a b", 30)
        val result = ProfileValidator.validate(broken, passwordProvided = false)
        assertIs<ProfileValidation.Invalid>(result)
        assertEquals(
            setOf(HOST_BLANK, PORT_OUT_OF_RANGE, USERNAME_BLANK, ROOT_TOPIC_INVALID, DEVICE_ID_INVALID, CLIENT_ID_INVALID, PASSWORD_EMPTY),
            result.errors,
        )
    }

    private fun invalidErrors(profile: ConnectionProfile): Set<ProfileError> {
        val result = ProfileValidator.validate(profile, passwordProvided = true)
        assertIs<ProfileValidation.Invalid>(result)
        return result.errors
    }
}