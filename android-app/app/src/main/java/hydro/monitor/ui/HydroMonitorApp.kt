package hydro.monitor.ui

import androidx.compose.foundation.layout.padding
import androidx.compose.material3.Icon
import androidx.compose.material3.NavigationBar
import androidx.compose.material3.NavigationBarItem
import androidx.compose.material3.Scaffold
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.ui.Modifier
import androidx.compose.ui.res.stringResource
import androidx.navigation.NavGraph.Companion.findStartDestination
import androidx.navigation.compose.NavHost
import androidx.navigation.compose.composable
import androidx.navigation.compose.currentBackStackEntryAsState
import androidx.navigation.compose.rememberNavController
import hydro.monitor.HydroMonitorViewModel
import hydro.monitor.ui.navigation.HydroDestination
import hydro.monitor.ui.screens.AboutScreen
import hydro.monitor.ui.screens.BackgroundSettingsScreen
import hydro.monitor.ui.screens.ConnectionScreen
import hydro.monitor.ui.screens.ChartsScreen
import hydro.monitor.ui.screens.DashboardScreen
import hydro.monitor.ui.screens.EventsScreen
import hydro.monitor.ui.screens.EventNotificationSettingsScreen
import hydro.monitor.ui.screens.SettingsScreen
import hydro.monitor.ui.screens.UpdatesScreen
import hydro.monitor.ui.theme.HydroMonitorTheme
import hydro.monitor.ui.components.WaterBackground

/**
 * Root composable: theme + bottom navigation + destination host.
 * Screens receive only immutable state; nothing here touches MQTT.
 */
@Composable
fun HydroMonitorApp(
    viewModel: HydroMonitorViewModel,
    requestedRoute: String? = null,
    onRouteConsumed: () -> Unit = {},
    onInstallApk: (String) -> Unit = {},
) {
    HydroMonitorTheme {
        WaterBackground {
            val navController = rememberNavController()
            LaunchedEffect(requestedRoute) {
                requestedRoute?.let { route ->
                    navController.navigate(route) { launchSingleTop = true }
                    onRouteConsumed()
                }
            }
            Scaffold(
                containerColor = androidx.compose.ui.graphics.Color.Transparent,
                bottomBar = {
                    val backStackEntry by navController.currentBackStackEntryAsState()
                    val currentRoute = backStackEntry?.destination?.route
                    NavigationBar(
                        containerColor = androidx.compose.ui.graphics.Color(0xE6142735),
                        contentColor = androidx.compose.material3.MaterialTheme.colorScheme.onSurface,
                    ) {
                        HydroDestination.entries.filter { it.showInBottomBar }.forEach { destination ->
                            NavigationBarItem(
                                selected = currentRoute == destination.route ||
                                    (destination == HydroDestination.SETTINGS && currentRoute?.startsWith("settings/") == true),
                                onClick = {
                                    navController.navigate(destination.route) {
                                        popUpTo(navController.graph.findStartDestination().id) {
                                            saveState = true
                                        }
                                        launchSingleTop = true
                                        restoreState = true
                                    }
                                },
                                icon = { Icon(destination.icon, contentDescription = null) },
                                label = { Text(stringResource(destination.labelRes)) },
                            )
                        }
                    }
                },
            ) { innerPadding ->
                NavHost(
                    navController = navController,
                    startDestination = HydroDestination.DASHBOARD.route,
                    modifier = Modifier.padding(innerPadding),
                ) {
                    composable(HydroDestination.SETTINGS.route) {
                        SettingsScreen { route -> navController.navigate(route) }
                    }
                    composable(HydroDestination.CONNECTION.route) {
                        ConnectionScreen(viewModel, onBack = { navController.popBackStack() })
                    }
                    composable(HydroDestination.BACKGROUND.route) {
                        BackgroundSettingsScreen(viewModel, onBack = { navController.popBackStack() })
                    }
                    composable(HydroDestination.EVENT_NOTIFICATIONS.route) {
                        EventNotificationSettingsScreen(viewModel, onBack = { navController.popBackStack() })
                    }
                    composable(HydroDestination.UPDATES.route) {
                        UpdatesScreen(viewModel, onBack = { navController.popBackStack() }, onInstallApk = onInstallApk)
                    }
                    composable(HydroDestination.DASHBOARD.route) { DashboardScreen(viewModel) }
                    composable(HydroDestination.CHARTS.route) { ChartsScreen(viewModel) }
                    composable(HydroDestination.EVENTS.route) { EventsScreen(viewModel) }
                    composable(HydroDestination.ABOUT.route) {
                        AboutScreen(onBack = { navController.popBackStack() })
                    }
                }
            }
        }
    }
}
