package hydro.monitor.ui.screens

import androidx.compose.material3.MaterialTheme
import androidx.compose.ui.test.assertIsDisplayed
import androidx.compose.ui.test.junit4.createComposeRule
import androidx.compose.ui.test.onNodeWithText
import org.junit.Rule
import org.junit.Test

class ChartsScreenInstrumentedTest {
    @get:Rule
    val composeRule = createComposeRule()

    @Test
    fun rangeSelector_keepsCurrentValueAndBothBoundsVisible() {
        composeRule.setContent {
            MaterialTheme {
                ChartRangeSelector(hours = 48, onHoursChanged = {})
            }
        }

        composeRule.onNodeWithText("Показываемый диапазон: 48 ч").assertIsDisplayed()
        composeRule.onNodeWithText("1 ч").assertIsDisplayed()
        composeRule.onNodeWithText("48 ч").assertIsDisplayed()
    }
}