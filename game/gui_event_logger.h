#pragma once

// Хук Gui::DeliverNetworkUiEvents — показывает, что реально доходит до GUI-слоя
// (eventId + полный JSON). Лог: logcat (tag packet_gui) + кеш игры gui_events.log
namespace GuiEventLogger
{
    // Установить хук (необязательный: если оффсет неверный — плагин не падает)
    void Install();
}
