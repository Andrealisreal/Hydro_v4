package hydro.monitor.data.profile

import hydro.monitor.domain.profile.ConnectionProfile
import kotlin.test.Test
import kotlin.test.assertEquals
import kotlin.test.assertNull

class ProfileCodecTest {

    private val profile = ConnectionProfile(
        host = "m6.wqtt.ru",
        port = 21189,
        username = "hydro",
        rootTopic = "hydro/home",
        deviceId = "dev-01",
        clientId = "hydro-android-c0de0001",
        keepAliveSeconds = 30,
    )

    @Test
    fun `encode then decode round trips`() {
        assertEquals(profile, ProfileCodec.decode(ProfileCodec.encode(profile)))
    }

    @Test
    fun `decode of an empty map is null`() {
        assertNull(ProfileCodec.decode(emptyMap()))
    }

    @Test
    fun `decode without mandatory fields is null`() {
        val values = ProfileCodec.encode(profile).toMutableMap()
        values.remove(ProfileCodec.KEY_CLIENT_ID)
        assertNull(ProfileCodec.decode(values))

        val badPort = ProfileCodec.encode(profile).toMutableMap()
        badPort[ProfileCodec.KEY_PORT] = "not-a-number"
        assertNull(ProfileCodec.decode(badPort))

        val emptyHost = ProfileCodec.encode(profile).toMutableMap()
        emptyHost[ProfileCodec.KEY_HOST] = ""
        assertNull(ProfileCodec.decode(emptyHost))
    }

    @Test
    fun `absent optional fields fall back to contract defaults`() {
        val values = ProfileCodec.encode(profile).toMutableMap()
        values.remove(ProfileCodec.KEY_KEEP_ALIVE)
        val decoded = ProfileCodec.decode(values)
        assertEquals(30, decoded?.keepAliveSeconds)
    }

    @Test
    fun `legacy tls preference is ignored because transport is always secure`() {
        val values = ProfileCodec.encode(profile).toMutableMap()
        values["tls_enabled"] = "false"
        assertEquals(profile, ProfileCodec.decode(values))
    }
}