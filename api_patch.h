#pragma once
// Подмена базового URL (servers.json и остальные /client/ эндпоинты) в blackrussia-client.
namespace ApiPatch
{
    // Вызывать как можно раньше, сразу после того как найден base .so.
    // Возвращает число успешно подменённых блобов (0..3).
    int Apply();
}
