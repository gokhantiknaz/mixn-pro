#pragma once

// Seri port -> LVGL keypad indev. Wokwi'de dokunmatik olmadigi icin
// UI'yi klavyeden gezmek/test etmek amacli. Gercek donanimda zararsiz
// (tus gelmezse hicbir etki yok).
//
// Tuslar (seri monitor):
//   n / j / TAB : sonraki oge      p / k : onceki oge
//   ENTER / SPACE : sec / bas      ESC : geri
namespace hal {
void keypadInit();
}
