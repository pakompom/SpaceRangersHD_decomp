# D56 — `RangerBaseNodes`, `PlayerPirates`, `CanSellItem`

## Что сделано

По `docs/remaining-functions-audit.md` (пп. 2 и 10) закрыты три функции.
Неизвестных функций `25 → 22`, строк регистрации биндингов `283 → 286`.

### RangerBaseNodes (aScriptFun.pas:62C060)

- `ShipInfo::base_nodes` (`TRanger.BaseNodes`, старт 200 в aRanger.pas:304);
  запрос и запись вторым аргументом. Оригинал кастует аргумент к `TRanger`
  без проверки, порт отвечает для любого разрешённого корабля.

### PlayerPirates (aScriptFun.pas:62A5E4)

- `ScriptFunState::player_pirate_partners` (`TPlayer.PiratePartners`);
  без индекса — размер списка, с ним — хендл записи (0 мимо конца).
  Наполнение списка — забота `ShipSetPartner`/разговорных экранов, порт пока
  держит только данные (партнёрство пишется `ShipSetPartner` из D21).

### CanSellItem (aScriptFun.pas:62A1C8)

- `ScriptItemInfo::can_sell` (`TScriptItem.CanSell`): аргумент — физический
  предмет (через обратную ссылку `script_item`) или хендл биндинга;
  несвязанный предмет отвечает 1, как оригинал при `Binding = nil`.
- `LinkItemToScript` без второго аргумента (форма свежего биндинга) теперь
  создаёт запись с `can_sell = true`, как aScriptFun.pas:5308; именованный
  биндинг флаг не трогает. Существующие ожидания `ItemInScript` не изменились.

## Проверка

`test_base_nodes_and_pirate_partners` в `script_fun_tests`: round-trip
базовых нод, подсчёт и индексация пиратских партнёров (включая 0 за концом),
ветвь физического предмета и ветвь биндинга `CanSellItem`, свежий биндинг
продаётся по умолчанию. Release и ASan — **81/81**.

## Отложено

- Наполнение `player_pirate_partners` из `ShipSetPartner`/fTalk (нужна
  привязка к экрану разговора), списание `base_nodes` улучшениями.
