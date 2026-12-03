#pragma once

namespace hydro {
namespace app {

/// @brief Вывести в Serial сведения о запуске контроллера.
///
/// @details Диагностика P0: причина сброса, модель и ревизия чипа, число ядер,
/// размер Flash, свободная память, версия прошивки и IDF. Логики управления
/// здесь нет.
void printBootReport();

}  // namespace app
}  // namespace hydro
