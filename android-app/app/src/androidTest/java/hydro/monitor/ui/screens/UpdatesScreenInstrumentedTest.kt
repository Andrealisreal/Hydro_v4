package hydro.monitor.ui.screens

import androidx.compose.material3.MaterialTheme
import androidx.compose.ui.test.assertIsDisplayed
import androidx.compose.ui.test.junit4.createComposeRule
import androidx.compose.ui.test.onNodeWithText
import androidx.compose.ui.test.performClick
import hydro.monitor.domain.update.UpdateChannel
import org.junit.Rule
import org.junit.Test
import org.junit.Assert.assertEquals

class UpdatesScreenInstrumentedTest {
    @get:Rule
    val composeRule = createComposeRule()

    @Test
    fun betaButton_isClickableAndSelectsBeta() {
        var selected = UpdateChannel.STABLE
        composeRule.setContent {
            MaterialTheme {
                UpdateChannelSelector(selected) { selected = it }
            }
        }

        composeRule.onNodeWithText("Бета").assertIsDisplayed().performClick()

        composeRule.runOnIdle { assertEquals(UpdateChannel.BETA, selected) }
    }

    @Test
    fun selectedBetaButton_remainsDisplayedAfterTap() {
        var selected = UpdateChannel.BETA
        composeRule.setContent {
            MaterialTheme {
                UpdateChannelSelector(selected) { selected = it }
            }
        }

        composeRule.onNodeWithText("Бета").assertIsDisplayed().performClick()

        composeRule.onNodeWithText("Бета").assertIsDisplayed()
    }
}