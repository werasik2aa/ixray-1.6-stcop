# IX-Ray STCoP — сетевой аудит и план исправлений

Снимок: `cleanup` / `842c3ce39`; эталон AT-Monolith `origin/clean_sync` / `4473278d820c6185f62e5a88d16ccce4499e3f55`. Сравнение локальных исходников, 30.12.2026. Это живой список: пункты уточняются по мере проверки, не считаются исправленными до завершения задачи.

## Границы

- Исправляем текущую реализацию IX-Ray, а не заменяем весь движок на AT. Оригинальная одиночная игра, FreeMP, DM, TDM, CTA, Artefact Hunt, dedicated, Viewer и остальные существующие режимы сохраняются.
- Общие действия и проверки принадлежат `game_sv_GameState` / game_sv_base или уже существующему общему классу; особенная логика — в режиме. Не дублируем классы, не плодим обёртки.
- Сначала согласование аудита. Затем отдельная законченная задача = локальный коммит, без push. Однотипные переносы файлов не дробить ради количества файлов. Сборка и runtime-тесты только по согласованию.
- SDK/third-party/tests и рендер AT не переносить. Совместимость Linux/Windows, исходных ресурсов и сохранений проверять отдельно. Не обещать совместимость сетевого wire-формата старого ЗП: миграция ID уже меняет протокол.
- Аутентификация, пароль, проверка доступа/владения и целостность пакетов не удаляются только ради меньшего числа пакетов. Различаем ненужные повторения и необходимые проверки.

## 1. P0 — разделение xrServer без изменения поведения

**Наблюдение:** `src/xrGame/xrServer.cpp` — 4232 строки, от транспортной авторизации до обновлений и ownership. В AT основное подключение 251 строка в xrServer_Connect.cpp, отключение 60 в xrServer_Disconnect.cpp; имеются отдельные process_event, ownership/reject/destroy, process_spawn/process_update, transfer, SLS и game export.

- Вынести реализацию подключения/отключения в `xrServer_Connect.cpp` и `xrServer_Disconnect.cpp` по назначению, сохранив декларации и внешние вызовы. Не переносить реализацию AT на этом механическом этапе.
- Отдельно определить границы process_event, spawn, update и save; переносить группы по смыслу, без нового слоя диспетчеров. Проверить CMake, Linux case-sensitive пути и исходные списки проектов.
- Проверить diff с учётом перемещённых тел и порядок статической инициализации, include-зависимости, owner-level context.
- Приёмка: ни один режим и обработчик не потерян, одинаковые пакеты и семантика до/после.

## 2. P0 — подключение, игрок и полный spawn

**IX:** xrServer.cpp:2166–2254 — Perform_connect_spawn с parent-first и защитой циклов (уже исправлено на cleanup); SendConnectionData обходит только entities. xrServer.cpp:2257–2288 — OnCL_Connected сначала Export_game_type/Perform_game_export/SendConnectionData, затем OnPlayerConnect для MP/RemoteTransport. game_sv_single.cpp:37–118,230–239 — PendingRemotePlayers, повторный OnPlayerConnect из Update, присвоение host actor, отдельное создание remote actor по позиции host и имени session client.

**AT:** xrServer_Connect.cpp:21–112,230–251 — OnPlayerConnect перед batch spawn; M_SV_SPAWNS, 32-bit chunks, SPECIAL_Write, offline-флаг, обход ALife registry + children, config finished. game_sv_single.cpp:127–200,314–359 — GetPlayer/SpawnPlayer, переподключение, OnPlayerConnectFinished.

- Разделить привязку существующего host actor, создание нового клиента, повторное подключение и отправку мира; сохранить штатные виртуальные OnPlayerConnect/Finished других режимов.
- Взять семантику parent-first из обеих реализаций, не возвращать CollectChildrenTree. AT вставляет ID в seen до обработки родителя и не проверяет результат; текущая IX защита потерянного/циклического родителя полезна. Не копировать рекурсивную lambda/временные флаги ради внешнего сходства.
- Связывать identity игрока с существующим actor при reconnect, а не дублировать actor/ALife. Проверить OnDisconnect, ownership, online/offline, ожидающие клиенты и сохранение инвентаря. Сохранить Viewer `RunInContext` и различие remote-SP/обычного SP.
- Определить последовательность: handshake → game type / player state → actor ready → parent-first world → config finished / client ready → initial task/info/map state. Проверить реальный протокол и условия готовности каждого режима, не переносить строку-в-строку.
- Поддержать более крупные записи через проверенные границы chunks, совместить Spawn/State/Update/Sync с `ALife::_OBJECT_ID`, `r/w_object_id`; сохранить AdvancedSerialization и актуальные поля IX.
- Приёмка: чистый SP, host+client, поздний join, reconnect, разные режимы, порядок parent→child, offline записи и отсутствие повторного actor/child.

## 3. P0 — handshake / время

**IX:** xrServer.cpp:2059–2125,2347–2423 — M_SECURE_KEY_SYNC, SecureSendTo, build auth, server access и digest; Level_network_messages.cpp:288,394 — парные клиентские обработчики. BaseClient / SteamNetClient — отдельная legacy time synchronization. В AT xrServer_Connect.cpp:114–142 — более прямое подключение, но прямо исключены external identity/build-auth challenge.

- Нарисовать фактическую цепочку сообщений, ready/verified/accepted состояний, количество round trips и дубли; не принимать «32 прохода» за уже измеренный факт.
- Проверка пароля, доступа, версии и отправителя остаётся. Если старый протокол нужен для штатных режимов, оставить; если имеются эквивалентные гарантии и доказано дублирование, убрать только лишние проходы целиком с обеих сторон.
- syncSamples, thread_sync, Sleep/polling и перенос времени из clean_sync — отдельная задача; RTT Steam не является смещением часов. Не привязывать CoP к обязательному Steam.
- Приёмка: локальный SP, LAN, удалённый client, dedicated, неверный пароль/версия, отмена соединения/timeout/reconnect.

## 4. P0 — действия инвентаря / OnEvent и владение

**Подтверждённое расхождение:** IX Inventory.cpp:959–974 — SendActionEvent проверяет лишь тип владельца; AT Inventory.cpp:594–607 — дополнительно CurrentControlEntity. IX xrServer.cpp:2999–3010 — GE_INV_ACTION ставит net_Ready и пересылает событие хосту даже без проверки CL->owner == receiver; AT xrServer_process_event.cpp:272–277 проверяет owner, accepted и ready.

- Отправка только из локально управляемого инвентаря, приём сервером от проверенного владельца; корректно разделить локальный input, исполнение авторитетного события и remote отображение. Событие не должно запускать себя повторно.
- IX Actor_Events.cpp:178–203 передаёт action через IR_OnKeyboardPress/Release(get_action_dik(...)), а AT :190–215 напрямую передаёт cmd. Проверить действующую сигнатуру клавиш IX и не ошибиться между DIK и EGameActions; проверить CMD_START/STOP и сохранение seeds.
- Inventory.cpp:1107–1131 — отложенная SendActionEvent после скрытия детектора, проверить реального владельца на момент завершения callback и отсутствие устаревшего inventory/двойной отправки. Отдельно пройти смену слота/пояс/рюкзак/быструю ячейку (Actor_Events.cpp:219–253), drop/use/eat; Eat/ClientEat сохраняются как разные роли.
- Общий обработчик владения должен проверять тип существующего объекта и связь с actor/owner. UI/HUD остаются локальными (уже есть MPFutWerasik cleanup). Не заменять серверные проверки клиентским IsMyCamera.
- Приёмка: два игрока, разные инвентари, смена слота и быстрый карман, задержка анимации, смена владельца, disconnect, отсутствие эха/неправомерной команды. Проверить остальные режимы.

## 5. P0 — SwitchState / OnStateSwitch / OnEvent

**IX:** HudItem.cpp:184–253 — SwitchState на сервере немедленно вызывает OnStateSwitch и отправляет событие; OnEvent вызывает OnStateSwitch только на клиенте; IX расширяет payload при eReload и содержит overlay. CustomDevice.cpp:286–297 — отдельная ветка перехода. **AT:** HudItem.cpp:146–195 — SwitchState ставит NextState и отправляет событие; OnEvent применяет переход, OnStateSwitch получает oldState, удалённый предмет синхронизирует NextState.

- Проследить каждый override и caller SwitchState / OnStateSwitch / OnEvent; выбрать один авторитетный момент применения перехода и исключить повторный вызов/потерю transition. Не удалять overlay, дополнительные IX анимации/детекторы и полезные механизмы.
- Отделить состояние объекта от отображения локального HUD. Синхронно обновлять необходимые state/next/old и фазу, не плодить специальные события, если штатная net_Export/Import уже переносит необходимое состояние. GE_WPN_UPDATE_AMMO уже отложен до проверки всей схемы, не удалять вслепую.
- Приёмка: повторное получение одного события, переходы show/hide/idle, interrupted animation, предмет в рюкзаке/у NPC/удалённого игрока, dedicated, смена владельца; нет двойного callback или зависших next state.

## 6. P0 — update / ALife / net_sync

**IX:** Level_network.cpp:233–290 — клиент посылает текущий объект (или holder) через M_CL_UPDATE, хост Objects.net_Export через M_UPDATE. xrServer.cpp:334–386 — MakeUpdatePackets фильтрует entities по owner/net_Ready/Net_Relevant, использует 8-bit chunk и ещё один `tmpPacket << Test.ID`; SyncWrite только FreeMP. xrServer.cpp:3853–3895 — Process_update: только local sender, UPDATE_Read + SyncRead для FreeMP; сравнение размера после чтения. Offline registry в обычном потоке не отправляется.

**AT:** Level_network.cpp:196–275 — M_CL_UPDATE_1OBJECT, M_CL_UPDATE_OBJECTS, отдельно M_SV_UPDATE_OBJECTS через ALife каждые 10 с; alife_simulator_base2.cpp:136–186 — net_Export/Import чанк с ID/секцией/UPDATE; Level_network_messages.cpp:156–172 — разбор; script_game_object3.cpp:1141 — net_Sync отправляет M_SAVE_PACKET_OBJECTS, net_Mirror + net_Save.
- Перенести идею: отдельная адресная online-репликация и зеркало offline ALife. Не копировать обход `object(start)` до map.size(): после u32 миграции ID разрежены, размер реестра не диапазон ID. Итерировать настоящий registry; планировать курсор так, чтобы при удалениях/добавлениях не зависать и не терять объекты.
- Проверить CObjectList::net_Export/Import и CSE::Net_Relevant, CGameObject::net_Relevant; разделить фильтр отправитель/получатель, актор/holder, server ownership. Не отправлять все offline на каждый кадр. Учитывать поздний join и смены online/offline.
- Сверить UPDATE_Write/Read, SPECIAL_* AT vs текущие Sync*, Spawn, State и размеры. В IX 8-bit chunk потенциально узок: проверять границы до чтения, а не после и не молча усекать. При переносе пересмотреть pack/chunk и парные reader/writer целиком.
- net_Sync — точечная синхронизация уже изменённого объекта, не ещё один постоянный loop; проверить net_Mirror / net_Save, client import, сжатие, доверенный sender, lifecycle и offline. Не менять Lua скрипты сейчас; API биндинг только при необходимости согласованного переноса.
- Приёмка: ID выше 65535 и дырки в диапазоне, online/offline, отсутствие объекта, обновления разного размера, invalid packet, сохранение/загрузка, позднее подключение, отсутствие повторных объектов и лишней нагрузки.

## 7. P1 — game_sv_single / game_sv_base

- За основу логики взять компактный AT OnPlayerConnect/GetPlayer/SpawnPlayer/OnPlayerConnectFinished, не переносить чужие class-specific типы вслепую. В IX уже есть ALife spawn_item_online и RemoteTransport; использовать существующие средства, сохранить все нужные OnCreate/OnTouch/OnDetach.
- Изучить общие для режимов операции в game_sv_base.cpp/.h, не выносить SP-specific ALife в общий слой. Не убирать FreeMP/DM/TDM/CTA/ArtefactHunt, scripted MP, spectator. Убрать PendingRemotePlayers только при доказанной корректной последовательности readiness.
- Отдельно проверить видимость локального и удалённого actor, event dispatch, game time и OnPlayerDisconnect. Сохранить уже исправленные MPFutWerasik-коммиты.

## 8. P1 — квесты / GameTask

**IX:** GameTask.cpp:355,369,701–715 и GametaskManager.cpp:97–107,187–285 — state по objective, активная цель, save/load; сетевого net_Export/Import нет. **AT:** GameTask.cpp:149–160,334–375, GametaskManager.cpp:376–420 — net_Sync при изменениях + full snapshot/merge по ID; game_sv_single.cpp:314–359 отправляет snapshot, info portions и map points после подключения.

- Перенести принципы full snapshot на join и изменения по событию, расширив схему до структуры IX (несколько objectives, состояние каждой, timers, map locations, active/read если нужно). Не заменить богатую исходную COP модель плоским AT CGameTask.
- Сервер авторитетен над завершением/выдачей/провалом. Клиент воспроизводит отображение без повторного выполнения наград и Lua эффектов; не дублировать map markers и квесты при импорте. Не копировать raw GiveGameTaskToActor из AT без проверки side effects.
- Ограничить количество/размер записей, обработать удаление и повторный импорт, client before level ready. Связать с info portions и map manager по необходимости, не переносить всю UI логику AT.
- Приёмка: новый квест, изменение нескольких objectives, поздний join, reconnect, fail/complete, карта/PDA, одна награда, сохранение совместимости SP.

## 9. P1 — автомобиль (отдельный системный аудит, не wholesale revert)

**IX:** 41 tracked file в Vehicles/Car. Car.cpp:118–124 — CARS/CAMS/CAST сохраняемые блоки; CarNetwork.cpp:237–496 — SyncRead/SyncWrite, :497–505 net_Export/Import только inherited; :509–649 отдельные seat/state reports каждые 200 мс. CarNetwork.cpp:650–668 — ручное копирование runtime → CSE в SP. CSE_ALifeCar::SyncRead/Write (xrServer_Objects_ALife.cpp:2198–2278). CarCameras.cpp:167 IsLocalDriver; CarInput.cpp многочисленные IsMyCar/owner checks. **AT:** Car.cpp:524–572+ net_Export/Import — другая схема, не drop-in.

- Выявить дубли state replication и владельца между CCar/CSE/seat messages/actor/holder; выбрать единственный источник каждой категории. Отличать сетевого владельца, реального водителя, пассажира и текущую камеру. H_Parent/Owner/H_Driver использовать по их фактическому контракту, не приравнивать пассажира к водителю.
- Сопоставить каждый Car*.cpp/.h с соответствующим AT файлом, включая двери, физику, сохранения, seat/holder, UI interaction. Оставить полезное: dashboard, detector, камеры, пассажиры, двери, визуальное взаимодействие, совместимые расширения (после проверки). Не переносить AT-only функции без нужды.
- Решить, что можно убрать после перехода на новый net_Export/Import, но не ломать IX сохранения и FreeMP из-за распаковки старых блоков.
- Приёмка: посадка/выход, водитель и пассажир разных клиентов, поздний join, смена владельца, отключение водителя, сохранение/загрузка, локальный UI не обновляется чужой машиной.

## 10. P0/P1 — CActorMP и границы переноса (уточнение 20:06)

- Более свежий ориентир сетевой логики: локальная `clean_sync_mt` (AT-Monolith, `c81292063ffa61e7738aaa80eb46637fc612ab10`), на 55 коммитов впереди локального remote-tracking `origin/clean_sync_mt` (`dc2dd2764b73f16295eda23898be200e5f2f70c4`). Сравнивать с исходной `clean_sync`, не переносить MT пачкой. HUD из MT не брать вообще.
- Текущая IX реализация `CActorMP`: `actor_mp_client.cpp/.h` (OnEvent, Die, use_booster, fill_state, net_Relevant, net_Export/Import и process_packet), связанные `actor_mp_server`, `actor_mp_state`; `object_factory_register.cpp:239–241` регистрирует actor для обычного и MP режима. FreeMP и configs_dumper также используют CActorMP. Не оставлять два конкурирующих класса.
- Заменить существующую реализацию CActorMP на адаптированную AT `ActorMP.cpp/.h`, `ActorMP_Network.cpp`, сохранив обязательные для других режимов контракты/связанные вызовы. Не удалять режимы и CSE без проверки фактических ссылок и различий протокола.
- Порядок существующих полей **IX-Ray net_Export/net_Import не менять**, в том числе базового CActor (`Actor_Network.cpp:83,251,274,375`) и прочих объектов. Не копировать расположение полей AT вместо IX, не вводить net_Mirror как компенсацию несовместимого порядка. Если добавляется новая репликация, согласовать sender/receiver и отдельно обеспечить совместимость. Не менять уже рабочие форматы без отдельного решения.
- В AT MT CActor::net_Export (`Actor_Network.cpp:131`) по условию OnServer отправляет ai_location и m_entity_condition; net_Import на :199. Проверить какие именно данные нужны IX для авторитетного состояния удалённого актёра; использовать существующую IX condition, не переносить BHS (body health system), аддоновые эффекты/поля Anomaly и зависимую от них логику. Сетевое поведение CActorMP отделить от обычного игрока и локального HUD, сохранив текущий HUD.
- Приёмка: обычный CActor в SP и CActorMP в соответствующих MP режимах, host/client/reconnect, удалённое управление, состояние и существующий порядок сериализации, отсутствие второго CActorMP и ссылок на удалённые реализации. Не импортировать исходники HUD/аддонов.

## 11. P1 — синхронизация диалогов / упрощение

**IX:** штатная цепочка `actor_communication.cpp:226` StartTalk → `CUITalkWnd::AskQuestion/SayPhrase` (ui/UITalkWnd.cpp:391,422) → `CPhraseDialogManager::InitDialog/SayPhrase` (PhraseDialogManager.cpp:53,71) → `CPhraseDialog::SayPhrase` / Lua action и precondition (PhraseDialog.cpp:107,126). Отдельные GE_DIALOG_* или M_COOP_DIALOG в текущем IX не обнаружены.

**AT clean_sync_mt:** xrServer_process_event.cpp:26–120,271+ (dialog_actor_scope, StartPlayerDialog/ProcessPlayerDialog, OPEN/SELECT/CLOSE); PhraseDialogManager.cpp:136–281 (net_Stop/Import/Export, m_net_dialog, m_net_choices, m_net_answers, revision); UI TalkWnd.cpp:269,301,342–356 + Level_network_messages.cpp:465 (ответ M_COOP_DIALOG).
- Не переносить весь MT UI: сохранить IX TalkWnd и штатный SP маршрут, адаптировать только получение списка реплик, передачу выбора и отображение принятого сервером результата.
- Одна авторитетная машина диалога на действительного actor/NPC через существующий CPhraseDialogManager. Сервер проверяет отправителя, партнёра, активную сессию, допустимую реплику и актуальность выбора. Условия, произнесение и Lua effects выполняются один раз, не параллельно на клиенте и хосте.
- В MT net_Export не просто пишет данные: продвигает dummy-реплики, закрывает завершённый диалог, увеличивает revision, пересобирает choices и очищает answers. Разнести действие с изменением состояния и отправку готового результата по существующим методам; повторная сериализация не должна выполнять действие заново. Не создавать второй PhraseDialogManager/копию графа. Устранить дубли существующих проверок и промежуточные копии там, где не нужны; оставить список разрешённых вариантов/revision или эквивалентную проверку против повторной/устаревшей команды, в том числе после повторного открытия того же NPC.
- По возможности убрать временную подмену `db.actor` / talk partners; явно использовать действительного говорящего в action/precondition. Но сначала проверить исходные CoP Lua callbacks: принимать raw замену actor context нельзя, если она меняет поведение сценария. Не переносить аддоновые Lua-скрипты из Anomaly.
- GE_DIALOG_OPEN/SELECT/CLOSE + один надёжный адресный ответ по факту изменения состояния достаточно как исходная модель; не синхронизировать каждое обновление UI/кадр, не слать произвольные Lua-вызовы. Проверить и при необходимости сохранить server-init диалоги, disable_break, finalizer, текст динамических реплик, эксклюзивность разговора, корректное завершение/очистку при уничтожении/выходе.
- Приёмка: два игрока у разных и одного NPC, правильные участники Lua callback, одна выдача квеста/награды, устаревший/повторный выбор, закрытие/открытие, гибель/отключение, совместимость исходного SP и текущего IX UI.

## Уточнение по фактическому clean_sync_mt (c8129206)

GitHub-ветка clean_sync_mt подтверждена на c81292063ffa61e7738aaa80eb46637fc612ab10; это текущий эталон вместо прежнего 4473278d8. Сравнили только необходимые исходники; ни HUD, ни изменения Anomaly не переносились. Ниже поправки к выводам первого сравнения.

| Область | Что реально в MT | Решение для IX |
|---|---|---|
| Connect | xrServer_Connect.cpp:20–111 — пакетный parent-first export, offline ALife; :229–249 — игрок создаётся до world spawn | Первым делом механически разнести xrServer, затем использовать порядок MT только для подходящего режима. Сохранить IX cycle/missing-parent guard и AdvancedSerialization. |
| Sparse IDs | Level_network.cpp:281–286 использует верхнюю границу highest ID + 1, alife_simulator_base2.cpp:136–153 — registry.lower_bound(start), не перебор всех номеров. Ошибка старой clean_sync с count=map.size() **уже исправлена** в MT | Адаптировать готовый подход; проверить sentinel, крайние ID, продвижение курсора и нагрузку. Не строить новый обход с нуля. |
| Offline import | alife_simulator_base2.cpp:156–183 проверяет размер chunk и NUL строки до чтения ID/section, потом UPDATE_Read | Сохранить текущий IX UPDATE field order. Ограничить чтение конкретной записью перед вызовом UPDATE_Read (границы в MT проверяются на уровне рамки, но reader работает с общим пакетом). |
| net update | Level_network.cpp:210–298 — owner actor и dragging; separate client, online broadcast, game time (1 с), ALife (10 с); :446+ — net_Update + UpdateSVCL; teardown deferred на main thread | В IX `M_CL_UPDATE` / holder и `M_UPDATE` / `M_UPDATE_OBJECTS` уже существуют; по возможности задействовать их. Не менять нумерацию действующих сообщений; новые сообщения согласовать. Не терять транспорт и multi-mode. Обязательно проверить многопоточный доступ к registry и teardown. |
| net_Sync | script_game_object3.cpp:1142–1147 уже делегирует Level().SyncObjectState; тот сериализует локальное состояние, читает его локально и надёжно отправляет M_SAVE_PACKET_OBJECTS | Взять общую точку вызова, но не переносить локальный deserialize/net_Mirror ради изменения формата. Проверить, какой именно эффект требуется IX и какие существующие net_Save/net_Load механизмы уже решают его. |
| Inventory | Inventory.cpp:596–609 проверяет CurrentControlEntity перед SendActionEvent; :611+ ограничивает локальную генерацию seeds | Проверка фактического владельца должна быть и в server event handler. Не использовать HUD из MT, никакого изменения формата GE_INV_ACTION. |
| SwitchState | HudItem.cpp:150–169: MT имеет g_at_client_fast_mode, NextState и event-driven OnStateSwitch | **Не переносить fast_mode или HUD из MT.** В IX исправить собственную цепочку выдачи/приёма состояния и не дублировать OnStateSwitch. |
| Single | game_sv_single.cpp:127,329–375,453 — создание/привязка игрока, конечная синхронизация info/task/map. OnPlayerConnectFinished также отправляет состояние HUD анимаций. | Перенести порядок, не методы HUD. Убедиться, что общий game_sv_base / MP режимы не зависят от SP-specific ALife. |
| Quest | GameTask.cpp:149,335/353 и GametaskManager.cpp:378/391 — отдельные snapshot и delta | Учитывать objectives IX, авторитетные действия и восстановление UI. |
| Car | В MT 19 Car*.cpp/.h против 41 файла IX в Vehicles/Car; Car.cpp:524–609 — net_Export/Import с health/fuel/rpm, gearbox и physics; ограничение до 24 элементов введено из-за 8-bit chunk. | Не копировать число 24 и не обрезать физику вслепую. Пройти уже существующие SyncRead/Write и отчёты; сохранить IX payload order, полезные UI/interaction/seat features и совместимые сохранения. |

### Очерёдность коммитов, после согласования

1. `xrServer_Connect.cpp` / `xrServer_Disconnect.cpp`: перенос текущих тел и общих зависимостей. CMakeLists.txt:5 glob recurse с CONFIGURE_DEPENDS, :96 server group — проверить case-sensitive имена и включение новых единиц трансляции. Затем при необходимости вынести process_event/spawn/update в отдельную механическую задачу.
2. Подключение: identity, game_sv_base / game_sv_single / CActorMP, parent-first, ready и отключение; не удалять multiplayer режимы. Сначала handshake оставить, оптимизацию необходимых/лишних сообщений отдельно.
3. Инвентарные OnEvent / SendActionEvent / pocket; владельцы/исполнители, состояние, существующий HUD. Затем отдельно SwitchState.
4. Online update / ALife offline / точечный net_Sync, без изменения порядка существующих net_* полей. Проверить client/host/dedicated и гонки при disconnect.
5. Квесты + info/map как согласованные snapshot/delta; отдельно диалоги, опираясь на штатный CPhraseDialogManager.
6. Car пофайлово и только затем конкретная чистка сетевого владения/репликации; не откатывать работающий интерфейс целиком.
7. Финальная ревизия handshake, ping/syncSamples, ownership, MPFutWerasik и остаточных повторов после закрепления рабочей схемы.

Статический аудит готов для начала работ; полный пофайловый аудит Car и каждого пакета делается внутри соответствующего этапа до правки. Не считать перечень доказательством runtime-исправлений.

## 12. P1 — синхронизация меток карты / локаций

В IX класс `CLocationManager` (location_manager.h:15) управляет AI-локацией; собственно метки — `CMapManager` / `CMapLocation` (map_manager.cpp:167–180,395–435,593). В MT map_manager.cpp есть net_Export, net_Import, net_Sync, M_MAPMANAGER_POINTS/M_MAPMANAGER_POINT; начальный снимок отправляется из game_sv_single::OnPlayerConnectFinished. При экспорте MT уже фильтрует IsLocalOnly, инкрементальный sync использует Serializable и исключает CRelationMapLocation.

- Перенести сетевое зеркало меток по локе: начальный снимок при join/reconnect, надёжные delta add/update/remove по существующей паре spot_type + ALife::_OBJECT_ID (позиционная метка — по её фактическому ключу). Не менять порядок существующих net_* полей и сохранений.
- **Собственную метку игрока Actor не синхронизировать.** В IX Actor_Network.cpp:691–695 Actor::net_Spawn сам добавляет actor_location/actor_location_p. Клиент не должен получать второй экземпляр своего маркера из snapshot/delta. Отличать автоматически создаваемые actor-маркеры, локальные UI-метки, реальных удалённых игроков и квестовую метку, привязанную к actor ID; не фильтровать все квесты по одному ID.
- Фильтровать согласованно на отправке (корректный count) и на приёме; при игнорировании записи всё равно прочитать/пропустить весь её payload, не рассинхронизировать следующие записи. Update существующей метки вместо повторного AddMapLocation, учитывать текущую локацию и наличие storage, смерть/смену actor, disconnect, удаление объекта.
- Приёмка: у каждого ровно один собственный значок, маркеры других игроков и квестов видны как задумано, корректное удаление, поздний join и повторный snapshot не дублируют метки. Сохранить существующий IX UI карты.

## Обновления оригинального develop перед сетевым этапом

Сравнение `3bf927ce4..a7468b2c1`: 15 оригинальных коммитов. Перенесены выборочно 12: HUD FOV (22d39a1bc), PDA hotkey (80739af24), hiding event (3179fb62a), legacy SDK spawn header (a7468b2c1), ODE wake-up contacts (e770d9007 с upstream self-test), два SDK/editor bugfix (33d9ba20d, ca7112866), три изменения автомобиля (33337e34e, 8db4c8d40, 95b0bc390), footprints v2 (128235b8d) и его build dependency (13bba3fa7 — фикс осколков). Конфликты разрешены в пользу существующей cleanup-структуры с добавлением смысловых правок. Не перенесены вынесение сайта/массовое удаление docs/AGENTS (4fdeb87ac) и изменения специализированного SDK MCP tooling (13057412b, efd1ed7a2): отдельная область, не нужна движку и сетевому этапу. При необходимости перенести инструменты отдельно. Сборку не запускали.

Префикс новых сетевых изменений: `AnomalyTogether:` (ранее `MPFutWerasik:`). По последнему решению Asvort старые метки остаются историческими; опубликованную историю не переписываем.

## Порядок / журнал

| Задача | Статус |
|---|---|
| Первичное сопоставление IX ↔ AT, границы работ | Выполнено (статический аудит) |
| 1. Механическое разделение xrServer | Ожидает согласования |
| 2–3. Подключение / handshake / identity | Аудит начат, изменения не сделаны |
| 4–5. Действия / ownership / state | Найдены расхождения, изменения не сделаны |
| 6. ALife и пакеты | Найдены расхождения, изменения не сделаны |
| 7–8. Single / quest sync | Перенос подготовить после согласования |
| 9. Car | Первичная карта цепочек; пофайловый аудит впереди |

Предыдущие связанные решения и MPFutWerasik коммиты: `doc/ixray-cleanup-audit.md`. Не считать этот документ доказательством runtime-багов без проверки игры; найденные расхождения — конкретные места для исправления/подтверждения. Ни код, ни сборка, ни push на этом этапе не выполнялись.

## Чекпоинт структурного этапа

- `88f7ec33b` разнёс 4232 строки xrServer.cpp по Connect/Disconnect, Update, Message, process_event, ownership, destroy, spawn, SLS и ID. Основной файл 405 строк до удаления wrapper.
- `49bc238a1` отделил Level_network_connect и Level_network_disconnect от отправки и циклов репликации. Основной файл 223 строки. Проверены исходные тела побайтово и баланс директив препроцессора; CMake glob подхватывает новые файлы. Сборка/runtime не запускались.
- `2c15c0655` убран невиртуальный proxy entity_Create (3 вызова перенесены на F_entity_Create); entity_Destroy сохранён, поскольку реально управляет ID и ownership.
- Уточнение №12: map_location.cpp:465,512 — ePosToActor может привязать полученную метку к CurrentEntity получателя. Проверять ID именно собственного player actor, а не наблюдаемого camera entity; snapshot и delta не должны привязывать чужой marker к себе. Нативная self marker одна на host и client, отдельные teammate marker только если нужны, повторный импорт идемпотентен, rejoin/respawn меняют ID корректно.

## Перенос транспорта из clean_sync_mt (c8129206)

- Старые BaseClient/BaseServer и SteamNetClient/SteamNetServer заменены едиными NET_Client/NET_Server и расширениями NET_ClientSteam/NET_ServerSteam/NET_Steam. Сохранены интерфейсы GameSpy, лимиты и профиль IX, SDK/Viewer.
- Пакетный ReceivePackets вместо двух фоновых потоков; ClientID отделён от дескриптора соединения для IP и Steam P2P. Пароль проверяется на сервере, Steam P2P ограничен друзьями.
- Steam overlay обрабатывает приглашения, не закрывая SteamAPI, которым уже владеет приложение. Для Steam P2P требуется активный Steam и корректный AppID; IP работает без него.
- Остаётся включить обычный single как сетевой по умолчанию, заменить цепочку создания игрока и перенести Level_network/xrServer, ALife и синхронизацию. Порядок существующих net_Export/net_Import объектов и SE UPDATE не менялся. net_Mirror не переносим.
- Сборка и полноценный тест двух клиентов не запускались по договорённости.

## Последующее решение: GameSpy и мультилока

- GameSpy (неработающий мастер-сервер, библиотека и браузер) удаляется из runtime. Lua и gamedata остаются без изменений: старые bindings MainMenu и CServerList работают как совместимые заглушки; прямой IP и Steam остаются.
- Старая активная проверка клиента, SecureSend и digest-баны остаются до отдельного согласованного переноса защиты на GNS/IP и Steam identity.
- P1 / отдельный этап после базового коопа: аудит незавершённой мультилоки. Сохранить OwnerLevel и RunInContext; проверить Viewer, разделение локального уровня и сетевого сервера, маршрутизацию объектов и переходы. Целевая архитектура: один сетевой хост и несколько серверных контекстов локаций, а не отдельный IP-сервер на каждую карту. Пока не менять.

## Доступность сессии и MultiView (позже)

- Обычный game_sv_single в перспективе один и тот же сетевой режим вне зависимости от доступности: offline (только loopback), friends (loopback + Steam P2P друзьям), online (явно выбранный сетевой хост).
- UseDirectConnection оставляем исключительно там, где нужен локальный транспорт SDK/MultiView; не используем его как переключатель режима сессии. Не реализуем выбор доступности до завершения базового порта.
- Перенос пакетной выдачи M_SV_SPAWNS: u32 длина + оригинальный Spawn/Update, сохранены порядок родитель/дети и FreeMP/AdvancedSerialization. Полная выгрузка offline ALife — отдельная последующая задача.

## P2 — Script Story ID и мультилока

- `CScriptStoryIDManager` (`src/xrGame/ScriptsSubsystems/StoryID/StoryIDManager.{h,cpp}`) — опциональный C++ реестр строковых story ID для Lua; не путать со штатным числовым `CALifeStoryRegistry`. Проверить, какие сценарии используют экспорт `story_objects_engine` при включённом `EngineScriptStoryID`.
- При портировании коопа пока сохранить оба реестра и их совместимость. Глобальный singleton и общие карты ID потенциально конфликтуют при нескольких контекстах уровня; проверить владельца и время жизни регистраций и удалений.
- Для будущей чистки рассмотреть индекс строковых story ID по интернированному shared_str или CRC с проверкой исходной строки при коллизии. Не заменять штатный `ALife::_STORY_ID` хешем строки: семантика числовых ID и коллизии должны остаться корректными.
- Отдельно проверить, что story ID локального игрока на госте не присваивается чужому actor и что повторный вход/уничтожение объекта очищают только его запись. Реализацию пока не менять.

## P2 — Local transport в Level / MultiView

- `Level.h/.cpp`, `Level_network*.cpp`: проверить `SetRemoteServer`, `RemoteServerEndpoint`, `UseLocalTransport`, `HasSessionName`, `RemoteClientID`, `GetClientID`, `UpdateRemoteServer`, `RemoteSmartZoneProxy`.
- Сейчас RemoteClientID дублирует ID базового IPureClient: CreateConnection и net_start_client2 устанавливают оба, а GetClientID ветвится по RemoteTransport. Проверить единый источник ID, жизненный цикл RemoteServer и отсутствие ошибочной передачи пакетов в другой Level при смене контекста.
- Локальный transport нужен действующему связанному Viewer/MultiView; не удалять вслепую. При будущей мультилоке отличить in-process endpoint от настоящего IP/Steam соединения, затем упростить повторяющиеся проверки и прокси, сохраняя SDK и режимы редактора.
- Особый кандидат: `CRemoteSmartZone` / `CLevel::RemoteSmartZoneProxy` (`RemoteSmartZone.cpp/.h`, `alife_simulator_script.cpp::SmartForScript`). Для Viewer локальная копия SE создаётся через Spawn_Write/Read, затем virtual-методы проксируются в контекст чужого Level. Кеш по ObjectID хранит два сырых указателя Remote и ServerLevel, явного сброса записи при уничтожении объекта или смене уровня не найдено. Проверить dangling pointer и несвежие свойства копии, наличие правильного Lua VM контекста и возможность отказаться от прокси при переработке мультилоки. Для сетевого гостя не использовать.

## P2 — Повторный разбор SE при проверке готовности спавна

- `CLevel::IsSpawnReady` в `Level_network_spawn.cpp`: текущая очередь полезна (ждёт завершения удаления прежнего объекта с тем же ID и готовности моделей), но для первого шага проверок создаёт временный SE и повторно читает Spawn_Read/ReadObject прежде, чем настоящий seobject_spawn снова создаст объект.
- После коопа рассмотреть хранение уже разбранного SE или заголовка/списка визуалов в записи очереди, проверить очистку при пропуске, повторном ID и disconnect; не блокировать кадр и не заменять существующую очередь IX костылём clean_sync_mt. Сравнить число разборов и время загрузки на массовом спавне, не менять формат пакетов ради этой оптимизации.
- `SpawnVisuals::Collect/Request`: Collect каждый раз читает visual/hud из INI и фактический visual SE; возможны повторные имена и лишний временный xr_vector для Request. Рассмотреть прямую обработку/перебор имён при сборе, а список сохранять только для IsSpawnReady, где он нужен между кадрами. Не добавлять без необходимости новый кеш/слой; сначала проверить, избавляет ли от повторного model_Request существующий Render.

## P2 - Контекст обновления сервера и Viewer

- `CLevel::net_Update()` (`Level_network.cpp`) проверяет `Server && OnServer()`, затем вызывает `UpdateRemoteServer()`, который повторно выбирает `RemoteServerEndpoint()` и запускает `server->Update()` через `GetOwnerLevel()->RunInContext(...)`. Для обычного хоста это обходной путь к собственному Server; название вводит в заблуждение.
- `UpdateRemoteServer()` также вызывается из `Level_network_connect.cpp` и `Level_network_map_sync.cpp` для локальной Viewer-связи. Проверить, где контекст уровня действительно меняется, и оставить его только там; обычный хост должен обновлять свой Server напрямую, если его контекст уже активен. Не удалять `RunInContext` вслепую: проверить подключение Viewer, параллельные уровни и обмен пакетами во время загрузки. До отдельного этапа мультилоки эту цепочку не менять.
- Lua-контекст мультиуровня: `level.name()` и другие `level.*` сейчас предполагают единственный активный Level. Проверить `level.script()`/`Services.ScriptEngine`, контекст вызовов Lua из объектов и глобального ALife. Предпочтительна одна авторитетная VM с явно выбранным контекстом локации, пока симуляция последовательна; отдельные VM на локацию рассматривать только при реальном параллельном исполнении, с явной синхронизацией story ID, квестов, глобальных скриптов и времени жизни callback. Не менять Lua API или VM в текущем порте коопа.

## P1 - проверка версии движка при подключении

- После удаления старого CD-key/FS-auth handshake добавить версию движка и версию сетевого протокола в запрос подключения. На сервере сравнить их до выдачи состояния игры и спавнов; несовместимого клиента отклонять с понятным сообщением.
- Проверка версии не заменяет пароль, фильтр адресов/Steam friends и проверку геометрии карты. Проверить одинаковые/разные сборки хоста и гостя (Windows/Linux, Direct IP и Steam); не возвращать старый многоэтапный challenge.

## P1 - восстановление актёра при переподключении

- Steam: связывать сохранённого ALife-актёра только с SteamID, полученным от транспорта. Проверить повторное подключение, сохранение/загрузку, инвентарь, смерть и смену карты.
- Direct IP: отдельная задача на надёжную идентификацию того же игрока; адрес, ник и предоставленный клиентом machine GUID не являются доказательством владения сохранённым персонажем. Пока не восстанавливать чужой актёр по этим данным.

## P1 - единый сервер и уровни

- OwnerLevel удалён из xrServer. Выбор контекста Viewer выполняется на стороне связанного CLevel, сервер использует активный Level(). При мультилокации один xrServer должен управлять загруженными уровнями из общего контейнера; привязка репликации к level_id и жизненный цикл загрузки/выгрузки отдельно, не создавать сервера для каждого уровня.

## P2 - стартовый loadout

- Для нового игрока использовать существующий CSpecificCharacter::SupplySpawn / ALife spawn_supplies, при пустом mp_actor брать настроенный набор actor. Не копировать текущий инвентарь хоста, не выдавать стартовый набор при reconnect, не править Lua и HUD.

## P1 - ревизия старых MP update

- MakeUpdatePackets/SendUpdatePacketsToAll и их отдельный PPMD/LZO-компрессор удалены. Для классических режимов временно оставлена прямая рассылка исходного UPDATE_Write/SyncWrite в M_UPDATE_OBJECTS без промежуточного массива и дистанционных квот. Coop продолжает live net_Export как в clean_sync.
- Проверить нагрузку и соответствие пакетов классических MP/FreeMP, когда дойдём до их адаптации. Не менять порядок payload и не возвращать отдельные зеркала.

## P1 - пакетное сжатие clean_sync

- Восстановлена упаковка M_COMPRESSED_PACKET с безопасным LZO, оригинальный размер и codec в заголовке. Проверить round-trip, повреждённые и плохо сжимаемые пакеты, большой initial spawn, онлайн и ALife.
- PPMd отдельно: текущий ppmd::stream ограничен VERIFY и может записывать за границы в Release. Не включать его для сетевых пакетов без проверяемого bounded decoder. LZO транспорта остаётся независимым.

## P1 - пакеты и смена уровня в мультилоке

- Перечисление M_* очищено от мёртвых обработчиков; M_CHANGE_LEVEL = 13, M_RELOAD_GAME = 15 и M_SWITCH_DISTANCE = 18 сохранены для существующих числовых вызовов Lua. Сверить остальные raw packet ID перед адаптацией AT и проверкой версии протокола.
- M_CHANGE_LEVEL_GAME сейчас меняет сессию/карту целиком. При мультилокации передавать уровень назначения и ID/контекст конкретного игрока, на сервере переносить его ALife-объект и детей между уровнями; не переподключать и не пересоздавать мир остальных игроков. Проверить переход хоста, гостя, несколько одновременных переходов и ресурсный жизненный цикл.

## P1 - Linked Viewer и телепортация старых MP-режимов

- LocalClients и прикрепление второго локального клиента удалены. Linked Viewer временно не подключается; при мультилоке заменить прежний in-process transport общей моделью уровней. IP/Steam и локальный хост не используют эту карту.
- M_MOVE_PLAYERS_RESPOND пока связан с net_PassUpdates и повторной отправкой телепортации в ArtefactHunt. Удалять вместе с заменой механизма перемещения; иначе игрок перестанет отправлять апдейты после телепорта.

## P1 - Оставшиеся связи с Viewer и mtNetwork

- create_direct_client и ReceiveLocalPacket в xrServer удалены. CLevelEditor в EditorLevel.cpp использует обычный AttachClient для прямого локального запуска; SDK не менялся. Linked Viewer временно отключён, вместо его транспорта нужно проектировать общую модель уровней.
- mtNetwork: перестроить обработку сети при мультилоке на массив активных CLevel, маршрутизацию по level_id, единое владение ALife и явный порядок обновления; не запускать несколько конкурирующих обработчиков одного сервера.
