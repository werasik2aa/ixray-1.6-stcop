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

## P1 - Actor fire parameters in co-op

- `CActor::g_fireParams` (Actor_Weapon.cpp) combines third-person camera, FreeLook, personal weapons in cars, real muzzle position and dedicated-server behavior. Preserve these features when adapting to Clean Sync, rather than replacing the whole function blindly.
- `HUD().GetWeaponAimRange()` (both branches) comes from HUDTarget using the local Level().CurrentEntity(), not the actor owning the item. Remote actors can consume the local player HUD result. Audit local/remote ownership and dedicated-server paths; only the local view may depend on global HUD/Device transforms.
- Inspect the existing network actor state and its replication together with weapon and vehicle events; verify host, guest, dedicated server, third-person and car passenger behavior. Keep the existing net_Export/net_Import packet order. Compared and adapted to clean_sync_mt: remote actors now take the world-space path before local HUD/camera logic; runtime verification is pending.
- Provenance: 25509f3fe (third-person camera), 6900a2a01 (FreeLook), eaf43159b0 / 280189d10b (muzzle), 4ff4c37bb (car HUD), 28c9a130c (dedicated server).

## P1 - Server authority for actor and ALife script operations

- Ported server guards for alife create/spawn/kill/release/teleport/register/clone and set_npc_position; client lookups remain available. Existing update and switch functions already require m_server.
- Script sprint and weapon-hide calls now target their own actor; server routes the existing events to the authoritative host inventory and the actual owning client. Local UI/ladder hide requests remain valid only for the sender-owned actor. Packet payloads are unchanged; verify in co-op and classic MP.

## P1 - OwningLevel / isLocalPlayer and multi-level context

- OwningLevel(): 34 matching source lines in 10 files (including declaration/definition); introduced by de117758c (wh1t3lord, 2026-11-27, parallel level viewers). The method returns CObject::OwnerLevel or falls back to *g_pGameLevel.
- xrEngine/xr_object.cpp (11 lines) and header (1): active/sleeping/crow lists, destruction, scheduled callback removal, CurrentEntity/ViewEntity/ControlEntity comparisons. CObjectList::Create/RegisterExternal set OwnerLevel and spatial database; GameObject.cpp directly uses OwnerLevel->Objects.net_Register/net_Unregister. These must migrate as one lifecycle unit, not just replace OwningLevel() with the global Level().
- R4 LightTrack.cpp (7 lines): environment, renderer, ObjectSpace, spatial query and ray tests. PHMovementControl.cpp (1): source object lookup on the owning level. Replacing with global level without context can accidentally read another map.
- Cars (13 lines across Car.cpp, CarCorpsePlacement.cpp, CarDoors.cpp, CarWheels.cpp, CarTireEffects.cpp): mostly CarTrace counters plus real collider and level bounds queries; ViewerPrimaryTests.cpp (1): ray pick. Remove obsolete viewer-only instrumentation separately; preserve actual per-level physics and rendering behavior.
- isLocalPlayer(): definition/declaration plus 3 current call sites, all in the recent actor/HUD and inventory authority changes. No other existing use; can remove the wrapper and express control-entity comparison at the call sites. OnServer() is not equivalent to local ownership, particularly on listen/dedicated servers.
- OwnerLevel search: 49 matching lines in 15 files; do not confuse CObject/CObjectList pointer with separately named HUD/tutorial/particles/anomaly/debug ownership members. g_pGameLevel is global (not thread_local); RunInContext and per-level services exist. Before removing object OwnerLevel, ensure one-server/multiple-level dispatch guarantees the correct context across physics, rendering, scheduler, destruction, and mtNetwork. Do not replace mechanically with global Level() while those paths still run outside the correct context.

- Status: user approved temporarily disabling old parallel Viewer sessions; StartSession is now blocked, without deleting Viewer source. OwningLevel(), CObject::OwnerLevel and isLocalPlayer() removed, single active game context restored. Object list retains its spatial-service binding and remaining objects unload before level services are destroyed. No new per-object ID field until the unified server level registry is implemented. Compile/runtime validation deferred.

## P1 - Unified multi-level server and ALife activity points

- One xrServer owns the loaded levels and a single ALife simulator; no per-viewer servers or isolated authoritative ALife instances.
- Put the authoritative loaded-level registry on xrServer; expose level_Find(level_id) (analogous to Objects.net_Find(object_id)). Reuse existing graph/level IDs rather than inventing another ID type. Unknown or unloaded levels must not resolve to the current global level.
- CSE objects retain their level identity through offline state (derive it from the game vertex where available). Live CObject can carry a level ID; cache a non-owning IGame_Level* only where needed and only with guaranteed lifetime. A level must unload its objects and queued callbacks before destruction. No silent fallback to a different active map.
- ALife online/offline selection based on activity points: level ID, position and radius for each connected player. An object goes online if any point on its level activates it; it goes offline only after leaving all relevant zones (with transition hysteresis). No assumption of a single db.actor.
- Server scripts receive explicit actor/object and level context. Provide player enumeration and keep UI/current camera client-local. Preserve existing Lua API where possible; multiplayer-specific mod logic must be adapted explicitly rather than silently using the host actor.
- Rework M_CHANGE_LEVEL_GAME, mtNetwork, spawn/despawn order, ownership transfer and per-level physics/render/scheduler routing together. Test concurrent players on the same and different levels, level unload/reload, reconnect, offline graph state and object destruction before enabling Viewer again.
- Status: design agreed; first finish the single-map clean_sync_mt port. Do not pre-create speculative level registries or change packet formats before the multi-level task.

## P0 - UpdateSVCL and current ALife switching

- ClientSend(bool force) replaced by UpdateSVCL() with distinct guest and host branches; SyncServerObjects(M_UPDATE) is the explicit save/level-transition state flush. Normal host co-op batch uses M_UPDATE_OBJECTS from the start, avoiding header rewrite; only the local authoritative server client can submit this batch; xrServer applies the SE update and broadcasts it.
- Preserve IX classic MP holder/ping path, file-transfer pump, main-thread ClientReceive, bounded compression and incremental 10-second ALife export; do not restore the Clean Sync pending-spawn queue. Actual runtime verification pending.
- ALife dynamic objects and groups now compare squared online/offline distance against all connected, accepted, ready players (host graph actor fallback for initialization). Cinematic point is additive, explicitly enabled/cleared, no SwitchCentreFrame. Client ALife replicas never calculate server distance. alife():actor() is again a graph actor lookup.
- Remaining: frame-update relevance should use nearest-player distance on server via the level interface; preserve camera distance on clients. Verify guest mount/dragging and owner transfer, Process_event/SwitchState/SendActionEvent, M_CLIENTREADY/conn_spawned_ids, and then CActorMP/game_sv_single, map, quest and dialogue snapshots.
- Follow-up: unified M_CL_UPDATE_1OBJECT for all modes (object ID + existing payload; no legacy ping placeholder). Live batch format is [u16 chunk size][object ID][payload] as in clean_sync_mt; client and server readers migrated together, FreeMP SyncRead/SyncWrite retained. Removed the duplicate SE-only object broadcast, keeping game-state updates. Old packet ID 7 reserved in log; M_CHANGE_LEVEL remains 13. Host-only synchronization remains necessary until the direct SE state synchronization/save path is fully ported.

## Upstream 2026-12-30: выборочный перенос

- `upstream/default` = `dd95d55d3`, `upstream/develop` = `6b4f85ae4`. Default отличается по дереву и истории от develop: не выполнять общий merge.
- Перенесены `3e63c1666` → `89505f6b7` (пустой сохранённый физический state раненного сталкера до контроллера движения), `381ff5bcb` → `fa2473b5d` (включение света фонаря после трансформации, сохранён процедурный Beam). Автор исходных правок сохранён.
- `76b12a443`: устранить повторный GE_INFO_TRANSFER, но не переносить запрет для Single — это теперь сетевой режим. Проверить при переносе infoportion/диалогов; использовать object ID.
- `79046235a`: гонка callback скелета, проверить отдельно по текущему API рендера и жизненному циклу объекта; прямой патч конфликтует с очисткой/разными путями рендера.
- `bd1c1dbff`, `d325ac314`, `6b4f85ae4`: деформация кузова, давление шин и проверка кости эмиттера стекла. Отложить до CAR/сетевого аудита, простой guard взять отдельно при проверке `PlayGlassBreakParticles` и `DoorDentOffset`.
- SDK, third-party, Lua/gamedata, косметические настройки UI и реорганизация сайта не переносились. HUD FOV/PDA hotkeys/hiding уже переносились из develop. Сборка не запускалась.

- UpdateSVCL: заменён предыдущий промежуточный вариант на схему clean_sync_mt c8129206: прямые M_CL_UPDATE_OBJECTS и M_SV_UPDATE_OBJECTS (без SyncServerObjects и Process_update в тике), M_GTIME_UPDATE раз в секунду, интервал 10000 / rate как в источнике. SyncServerObjects только для существующего сохранения/смены уровня до переноса ServerSave; очередь spawn не переносилась.

- Следующий этап: параметры `psNET_ServerUpdate`/`psNET_ClientUpdate` получать с сервера при подключении (согласованная частота вместо локальных CVAR); пока оставить `Server ? psNET_ServerUpdate : psNET_ClientUpdate`.
- Перенос сохранения: `ServerSave` использует текущий `net_Export`/`UPDATE_Read` локально перед сохранением, без `net_Mirror`, `ClientSave`, `SyncServerObjects` и сетевого `Process_save`. `Objects_net_Save/Load` передают `M_SAVE_PACKET_OBJECTS` с u32 размером записи и object ID. `AdvancedSerialization` сохраняет собственный путь без повторного legacy-вызова; синхронизация advanced-снимков гостям — отдельно. Перегрузка машины через консоль пока сохраняет legacy-пакет, как до переноса. Проверить сохранение/загрузку и смену уровня в реальной игре.
- `CLevel::Send` по clean_sync направляет пакет напрямую в сервер по его реальному host ID, иначе в IPureClient. `OnMessageSync` оставлен для текущей MT-блокировки; обходы `UseDirectConnection`, `LevelDesc.RemoteTransport` и принудительный phTimefactor удалены из Send.

## P0 - Completion of Level / xrServer port (2026-12-31)

- Keep the current task focused on Level_* and xrServer_*. CActorMP full port from clean_sync_mt is a separate task; do not redesign the actor factory in this pass. In the reference, class_registrator registers O_ACTOR as CActorMP / se_actor_mp.se_actor_mp, and g_sv_Spawn selects the actor section for the local player. Both sections use the same CLSID. Review explicit local/remote class selection, CSE_ALifeCreatureActorMP and title-compatible section defaults later, without editing shipped Lua/configs now.
- Network input: GE_INV_ACTION carries semantic action ID and start/stop flags. Later audit remote script press/release callbacks (the existing physical key callbacks use client key bindings); do not route guest commands through the host keyboard. Keep camera/HUD local. Audit actor condition/dead-body replication together with CSE UPDATE layout, world vs local ownership and GodMode.
- Connection stages renamed to the clean_sync_mt structure; retain IX-Ray asynchronous asset loading. RemoteLevel/RemoteClientID/UseLocalTransport and old linked Viewer adapters are still present and disabled; remove/rework their callers as a separate multi-level transport task, not by changing only a getter.
- ClearAllObjects now dispatches reject and destroy directly during disconnect, rather than submitting the same events through the budgeted queue. Preserve IX-Ray GE_DESTROY semantics (GE_OBJECT_DESTROY only removes an ALife replica). Reject retains the current object ID + optional byte, not the extra Clean Sync object ID. Server-side ownership take checks a live actor regardless of game mode; reject keeps real parent/children validation. Verify trade, forced take, corpse looting, rapid disconnect and reconnect in co-op and classic MP.
- Disconnect: save current server-side object state and inventory via ServerSave(false, true) before switching the guest ALife actor offline, as in the Clean Sync disconnect flow. The transport already detaches the client after OnCL_Disconnected; do not detach twice. Verify reconnection position, inventory and saved state.
- SendTo_LL identifies the local host by SV_Client/ClientID and calls Level().OnMessage; the host no longer needs system configuration packets. Remote clients retain buffered transport. SendBroadcast uses a direct loop over the locked client vector.
- UseDirectConnection: superseded by the host/guest connection changes below; old branches and flag removed. Editor runtime verification remains pending.
- Perform_destroy: clean_sync_mt detaches an existing parent before destroy. Preserve our separate keep_alife path for online/offline ALife and ID reservation; do not copy the reference GE_OBJECT_DESTROY where IX-Ray requires GE_DESTROY or GE_DESTROY_REJECT. Process_event_destroy creates the batch unconditionally when necessary, even if the reject fails; only the root command checks sender ownership.
- PlayersMonitor replaced with the Clean Sync vector and csPlayers. Broadcast, buffered sending, statistics, cleanup and disconnect now iterate the vector; old FindClient/ForEachClientDo variants remain only for the unported game modes. Client storage stays locked while traversing or removing; disconnect uses the message lock before the player lock.

## Host / guest connection (2026-12-31)

- Removed DirectConnection/psNET_direct_connect and its client/server flags, local loopback handshake and pending-client queue. The host creates its own client (ID 1) in CLevel::Connect2Server and marks its connection/sync complete; guest socket handshake remains. Host game messages are delivered directly to Level().OnMessage; no ReceiveLocalPacket nor system-config packet to the host. Remote peers still pass address/password checks. Offline single uses no listener; LAN and Steam retain their transport selection.
- Audit `CLevelEditor::net_Start`: it now uses the same host attach path; preserve editor-specific resource loading, CFORM, physics, HUD, startup and shutdown. Test editor simulation, non-MP and Windows/Linux builds separately when builds are allowed; SDK unchanged.
- Host uses its existing player state instead of serializing M_CREATE_PLAYER_STATE or M_CLIENTREADY to itself; the spawn/config messages are internal Level::OnMessage deliveries. Removed host loopback port/password injection from client options. Guest packet layout remains unchanged.
- cl_Process_Event: mirrored Clean Sync CSE OnEvent dispatch on client ALife replicas (packet cursor restored before runtime dispatch). IX-Ray retains separate GE_OBJECT_DESTROY, GE_DESTROY and GE_DESTROY_REJECT semantics and Game().OnDestroy. Sound prefetch stays Lua-compatible; it uses one registry insertion/lookup.

- CHudItem sends only the state byte; CWeapon::SwitchState/OnEvent now own weapon reload substates as in clean_sync_mt. No changes to weapon/CSE UPDATE layout. Overlay starts in OnStateSwitch on receipt of an authoritative state, including the guest HUD; client overlays update visual timing and play the idle base when complete, but do not replay suspended gameplay motion marks or animation-end callbacks. Host resume semantics are retained. Verify tri-state reload phases, custom devices and overlays.

- GE_WPN_STATE_CHANGE: ported Clean Sync state/substate/ammo type/ammo count/next ammo event. IX-Ray retains its packed ammo type byte and packed ammo count u16 (magazine and grenade fields), so the weapon event is six bytes; CSE consumes the first five, runtime consumes all six. Generic CHudItem remains one byte. CSE wpn_sstate is transient; existing STATE/UPDATE serialization is unchanged. Test guest reload, magazine and grenade-mode transitions; chamber state remains in existing UPDATE/GE_WPN_UPDATE_AMMO.
- Re-reviewed upstream 3e63c1666 (local 89505f6b7): commit message identifies wounded stalker snapshots with zero physics sync items. SpawnCharacterCreate creates a movement controller, after which PHGetSyncItemsNumber returns one. Earlier mismatch branch discards the snapshot, whereas RestoreNetState consumes it and calls ClearSavedBones. Retain the narrow fix pending wounded NPC save/load/recovery and coop tests.
- Re-reviewed upstream 381ff5bcb (local fa2473b5d): R4 light starts at (0,-1000,0); set_active(true) registers it spatially and explicitly logs uninitialized position in Debug. Delaying first activation until the transform is ready fixes that ordering; already-active lights return before registration. Retain pending R1/R2/R4 actor/NPC torch, attachment and power-loss tests. Neither upstream commit is runtime-verified in this fork.
- ClientReceive now moves each queued packet and releases the queue before processing it. Invalid short packets are rejected at IPureClient::OnMessage; the packet header is parsed once at dispatch. M_EVENT and M_EVENT_PACK dispatch directly when ready and no pending ordered events/spawns exist; otherwise keep the existing IX-Ray queue to avoid events overtaking async model loading. Packed event lengths and embedded message types are checked. M_CL_UPDATE_OBJECTS and M_CL_UPDATE_1OBJECT use the Clean Sync CalculateCrPrSteps (bounded by available physics steps and 10); removed the empty-correction-list gate, retain actor registration. M_SV_UPDATE_OBJECTS uses the guest ALife registry regardless of mode. Demo, legacy MP messages and decompression order retained. Test on host/guest and with queued async spawn, ownership/destruction, and demo playback. Quest, map, dialogue and other new packets await paired senders.
## NPC live replication

- Clean Sync (c8129206) exports stalker inventory slot/item/strapped state, attachments, five animation channels and visible players; monster direction targets, four motion channels and animation index. Its inherited creature payload is not IX-Ray CSE UPDATE compatible.
- IX-Ray's original NPC runtime prefix remains CSE-compatible: health, timestamp, flags, position, four floats, team/squad/group, two graph IDs and two float distances, followed by stalker start dialog. M_UPDATE for saving still writes only this prefix; M_CL_UPDATE_OBJECTS additionally writes the live state. No SPAWN_VERSION or STATE/UPDATE field order changes.
- Stalker and monster net_Export/net_Import now carry the Clean Sync fields plus former IX-Ray wounded/talk/head direction and monster sound/custom state. Stalker uses host visual memory for current remote-player visibility, preserves attachment ownership and no longer discards the whole received base state. Removed NPC SyncRead/SyncWrite and obsolete ai_stalker_state_net.*. Old FreeMP animation events retained pending separate review; other classes' Sync hooks unaffected.
- CCreature uses current position/time; remote NPC interpolation updates physical position and model/body rotation; snapshots carry valid health and torso roll. Rat write/read mismatch fixed (four float angles, two graph-distance floats before eatable item).
- Still verify NPC movement, wounded state, active item/attachment changes, animations, corpse physics, special monster abilities and save/restore on host and guest. No build or runtime tests yet.
- AdvancedSerialization left intact by decision; possible later use for per-player save chunks, not a replacement for current network format.
## net_Export / net_Import audit and single-mode authority

Compared current declarations/packet operations against the Clean Sync MT source c8129206 (including relocated CustomMonster.cpp, ai_stalker.cpp and Car.cpp), and inspected relevant IX-Ray CSE UPDATE readers/writers. This is a static audit, not a successful runtime or full byte-for-byte test.

- Actor: Clean Sync timestamp/alive/position/ragdoll/condition layout is different from IX-Ray CSE (health/timestamp/flags/position/pose/team/squad/group + movement/accel/velocity/radiation/slot/physics). Keep the latter. Raw host relay uses actual controlled player distinction, clients do not assign host team/squad/group. Client hard correction beyond 10m, reset interpolation on MoveActor. Still need to reject stale client pose after intentional host teleport and synchronise actor ragdoll/condition without changing the CSE prefix. M_MOVE_PLAYERS/RESPOND remain for classic AH/CTA until those teleport protocols are replaced safely.
- Creature, stalker, base monster, rat: common prefix and graph fields preserved, live-only NPC extension as above. Clean Sync additionally synchronizes compressed ragdoll bones, monster abilities and special effects; these still need paired replication and runtime verification. Remove remaining old animation event/physics prediction paths after verification; no unrelated mode deletion.
- Crow / phantom: restored world transform after setHPB (which clears translation); phantom now writes the CSE-compatible health/time/flags/position/pose/team/squad/group sequence instead of three dummy values preceding timestamp. Clean Sync additionally transmits state, interpolation and phantom target. These state machines still need server-authoritative update before full replication.
- Trader: existing CSE UPDATE is empty; live-only money field now has both writer and reader, rather than consuming eight bytes from the following record. Money changes are host-authoritative and broadcast in coop too.
- Inventory item / physics object: IX-Ray SPHNetState/CSE update format already matches without Clean Sync's extra leading timestamp. Removed single-mode suppression of free-world item/physics updates; zero record for parent/no shell/no sync; one actual physics state per record, replace duplicate same-frame snapshots, client interpolation only. Keep door-specific logic and verify pickup/drop, physics, ALife switch, save/load.
- Weapon family: retain IX-Ray existing chamber, addon, packed magazine and grenade fields. Clean Sync WGL writer emits grenade mode after inherited while its reader expects it before inherited; IX-Ray base and CSE both put it first. WeaponAmmo, WeaponMagazined, shotguns, automatic shotgun, RPG7, mounted/stat MG, armor/helmet, magazine, torch and flamethrower have matching current paired operation orders or inherited payloads; validate mixed-magazine counts/type bounds, grenade switches, chamber and attachments. Existing optional M_SPAWN_FLAG_A branched wider count format requires a compatibility test; currently not emitted by default. Do not transplant Clean Sync simplified weapon fields.
- Car/holder/helicopter: currently CCar/CHelicopter net_Export only inherit the base; meaningful state lives in old SyncRead/Write (legacy FreeMP). Transfer Clean Sync engine/fuel/RPM/transmission, seat and physical state with preserved CSE save format during separate CAR pass. Mounted/static guns and holder export chains must be checked with remote ownership.
- BreakableObject, HangingLamp, AnomalyZone, FlameCanister and eatable/inventory object wrappers mostly inherit or send no extra fields; verify destruction, torch/lamp activation, anomaly events, fuels and condition instead of copying unrelated payloads. CtaGameArtefact custom exporter is commented-out, not a live mismatch. ScriptBinder callbacks are wrappers, not a reason to change CSE serialization.
- Object list batching and ALife export retain u16/u32 chunk framing respectively and object IDs; Clean Sync ALife uses different fields and class names, IX-Ray already has sparse-ID lookup and compressed batches. PlayerState differs broadly across legacy MP modes; keep paired IX-Ray fields whilst adapting game_sv_single. SPHNetState uses current full floats/vector codecs, not Clean Sync's smaller net_Save formats applied to a different packet.
- IsGameTypeSingle now selects rules/compatibility, not authority: local input uses CurrentControlEntity; host-only save/load/reload and switch distance; host-only money and item-condition decisions; pause only standalone host (demo allowed); physical interpolation on clients. Retain true legacy-mode rules, CSE save format branches, resource/archive startup paths and ALife-mode selection. Pending: multi-level M_CHANGE_LEVEL ownership/permission and destination routing, viewer remnants (UseLocalTransport/RemoteTransport), old MP stats, separate actor interpolation modes, guest reconnect and map/engine version negotiation. No runtime verification yet.
### Local actor ownership

- Follow clean_sync_mt: `Actor()` returns `g_actor`; spawn binds it only when LOCAL and ASPLAYER are both set, including dedicated builds if they spawn a local player. No CActorMP RTTI or forced spawn flags. Destruction clears only its own pointer.
- Removed `GActorInterface` and `SLevelServices::Actor`. Cross-DLL renderer/editor/UI callers use a single read-only accessor to the active game's actor, instead of storing another global pointer. Viewer uses its existing session state until its future rewrite. Verify host, guest, dedicated and classic MP local spawn and respawn, HUD and editor DLL linking on the next build.

### Multi-level reconnect and actor conditions

- Multilevel TODO: game_sv_Single::SpawnPlayer moves an existing offline player to the host when its game-graph level differs or distance exceeds 30 m. Once multiple levels are active, retain Eold's graph ID, node ID and local position; select/load that level instead. Only use host-relative placement for newly created players or explicit recovery. Do not compare distances across levels.
- Actor condition replication uses Clean Sync base fields plus native IX-Ray addiction values and bleeding/movement state; no BHS, addon timers or raw medicine struct. Only the live server-to-client update gets the extra fields; CSE UPDATE and save layouts stay intact. Local prediction is still corrected by the host; booster/medicine and wounds by type require their own review.
- FreeMP GAME_EVENT_MP_ACTOR_SPAWN only restores optional SQL data. M_CLIENTREADY initially spawns a spectator; move restoration to actual authoritative actor spawn after reviewing the SQL worker lifetime, not the client packet.

### FreeMP retirement

- Per the latest decision, retire standalone FreeMP. Single/coop remains the ALife mode; old freemp/fmp launch tokens resolve to single. Removed sv/cl/UI classes, class registrations, old SQL runtime and actor-spawn event, obsolete trade/repair/money senders, and single-compatible predicates. Kept old numeric mode/CLSID metadata for SDK and existing maps, and reserved retired event numbers. No SDK, Lua, or asset edits.
- Retained the standalone SQL utility only; xrNetServer no longer links the optional FreeMP SQL library. ScriptEvent moved to the common xrGame header without changing the Lua API.
- CAR/Helicopter: legacy FreeMP SyncRead/SyncWrite dispatch removed; retain the actual vehicle synchronization implementations until the dedicated vehicle port puts useful fields into net_Export/net_Import. The old FreeMP-only car input/seat/state handlers were removed with the mode; co-op vehicle authority must be designed properly before restoring the event path. Do not let arbitrary clients claim car ownership or overwrite health/fuel.
- VoiceChat/VoiceSender and sound recorder remain available; the old FreeMP client was their owner. Move ownership/input/UI to game_cl_single and replace assumptions about game_cl_mp before enabling co-op voice. Trade/repair/money must have authoritative co-op validation instead of the retired client-price packets.
- Test classic DM/TDM/AH/CTA respawn points, single/coop load, legacy map metadata, net event enum values, and optional utility builds. No build or runtime test yet.

### Single/coop, shared information and artefacts

- Compared both game_sv_single/game_cl_single against clean_sync_mt. Retained IX-Ray ALife/edition setup, loading and Steam reconnect; ready establishes PlayerState GameID, guest clock uses network values rather than its local ALife clock. Reference addon loadout, unused client restriction wrappers, duplicate ready event and unsupported respawn path not copied blindly. Quest/map/dialog replication still needs native format adaptation (reference calls interfaces absent in IX-Ray).
- Player story information lives in existing CInfoPortionRegistry entry 0 (already used by compiled condlists); only old host actor entries are migrated, preserving INFO_DATA.receive_time without replay. All actor wrappers use shared entry; NPCs retain object IDs. Local UI flags do not travel. Guest GE_INFO_TRANSFER requests require its own accepted actor, route through host, then broadcast after host applies. Kept original source-ID payload; direct ALife API sends raw add/remove deltas and initial M_SERVER_INFO_PORTIONS is chunked, reliable and guest-only, preserving UI flags. Actor/NPC corpse info separated so looting a player cannot clear the story registry. Test host/guest dialogue, guest reconnect, repeated story flags, direct ALife script changes and old saves. Semantic authorization of dialogue requests, NPC corpse info synchronization and quest/map/article state remain open.
- M_MOVE_ARTEFACTS sender and receiver retired; wire number reserved. Artefacts now use normal CSE-compatible item physics UPDATE plus host spatial replication when shell-less. CTA recalculates server position/state directly; normal active-shell co-op interpolation preserved. Test CTA return, pickup/drop and reconnect; periodic replication replaces the old one-shot reliable teleport.
- CPsyDogAura resolves Actor() per update rather than retaining an actor pointer or asserting before spawn. Balance post-effects only for the local actor; update uses pointer, destroying remote actor cannot clear local actor effects. Source IDs resolve live objects to avoid stale cached pointer access.
- ALife graph actor selection requires LOCAL + ASPLAYER and a real actor (editor writes ASPLAYER, Spawn_Write(true) adds LOCAL). Preserve start-position logic on host. clear_actor wrapper removed; graph removal clears m_actor only if the object is genuinely unregistered rather than being moved/offlined. Test legacy all.spawn, saved world with remote actors, guest reconnect, level transition and deletion. No builds or runtime tests yet.


### SLS and Viewer resource teardown (2026-12-31)

- SLS_Clear delegates to Perform_destroy until entities is empty; do not clear raw CSE pointers without freeing their IDs and owners. Test inventory, nested containers and old MP OnDetach callbacks when hash-map order differs from the old root-first traversal.
- Perform_destroy takes the ordinary recursive removal path from clean_sync_mt, while keep_alife preserves offline inventory and ID reservations. Do not reintroduce the reference's free/reallocate-ID path or use GE_OBJECT_DESTROY for an ordinary offline transition.
- LevelSpawnIds is a Viewer/resource-toggle implementation detail: SLS_Default records level.spawn entities, UnloadSpawnResource uses the set to unload only those entities, Perform_destroy erases destroyed IDs. Leave it temporarily for LevelResources/editor compatibility. Remove/replace the registry as part of the future MultiViewer redesign, rather than clearing an unrelated live world.
- Follow-up: CALifeSwitchManager::remove_online owns the recursive offline transition, marks each preserved CSE offline, releases non-saveable descendants and clears client data. Attached inventory does not enter the offline graph as a root. xrServer::Perform_despawn now only removes the live entity and publishes its destruction, keeping its ALife ID; Perform_destroy handles ordinary recursive deletion. LevelSpawnIds is erased centrally in entity_Destroy for every deletion path. Client set_offline remains the replica registry path. Verify nested inventories, group member switches and guest reconnect.
- Unified server-to-client destroy notification: GE_OBJECT_DESTROY + bool permanent (1 byte). false despawns the live object and keeps CSE; true removes the CSE and live object. The client detaches a runtime parent before destroying a held item. GE_DESTROY stays as the client request/internal runtime event and GE_DESTROY_REJECT can still read older queued events. Permanent event destruction suppresses the duplicate ALife unregister notification; direct release publishes permanent=true. Packet readers and writers now require the same engine build; validate mixed inventory, unrelated deaths and offline ALife deletion. Added packet flag round-trip selftest; no build run.
- GE_DESTROY is a host-internal request only: CGameObject::DestroyObject exits on a guest before changing object_removed, and the server rejects non-host requests even for owned objects. Removed Local/Remote predicates from associated destroy paths in favor of server authority and routed phantom/rat requests through DestroyObject. Verify that guest item consumption, remote-owned item expiration, and object cleanup are driven by server logic; never restore arbitrary client destruction to fix a missing gameplay event.
- Removed the CALifeSimulatorBase::server_ptr() accessor. Active-level authority uses OnServer/OnClient; ALife internals retain their existing m_server lifecycle guard and server() reference. Existing Viewer routing compares the remote level AI simulator identity instead of the raw server pointer; redesign Viewer, shared ALife and single xrServer together later. Registry teardown without a live level avoids cross-object callbacks.
- Group UPDATE version is fixed at 138 (introduced by 11d2d2410); GUID SPAWN_VERSION bumps do not omit group data in version-138 output. Original version-138 saves with no group UPDATE remain readable at EOF.
- ALife object registry teardown preserves separate unregister and memory-free passes. Replace the remaining active-Level dependency of unregister/MapManager callbacks with explicit world/level ownership during the single-ALife multi-level redesign; do not run callbacks against a destroyed level.
- Native script story IDs: CScriptStoryIDManager exports the complete string-to-object registry before guest spawns, and sends a fresh snapshot only when the registry changes. Reliable bounded packets use M_SV_STORY_IDS with a reset flag; numeric story IDs and CSE STATE layout are unchanged. The registry remains optional (EngineScriptStoryID); Lua-only registries are not modified. Verify runtime registration, unregister, large registries, reconnect and mixed resources.
- Transport: Clean Sync 512 KiB maximum and 256 KiB batch threshold, u32 multipacket lengths and compressor size results. Packet buffers are lazy (256-byte initial allocation, geometric growth); small IX-Ray allocation pools retain seven capacity classes through 16 KiB, larger buffers grow with realloc. Existing B.data and spawn/save layouts remain; u16 individual object chunks still enforce their independent size limit. Both peers require this build; packet dump magic BIN4 identifies u32 lengths. Added large-packet and empty-buffer selftests, not run.
- Removed WorldTeardown/IsWorldTeardown from seven call sites. CLevel::remove_objects stops simulation updates, detaches runtime ownership using an object snapshot, drains CObjectList::DestroyQueued, clears old server entities and pending packets without running fake frames. Native relcase remains before memory deletion; Lua relcase skips dying recipients. Individual ALife group removal unregisters members explicitly; whole registry teardown does not run ordinary Lua/MapManager unregister callbacks. Guest ALife now explicitly destroys/frees before level resources; host disconnect likewise destroys ALife before base net_Stop. Audit quickload with guests (existing guest QuickLoad path needs separate server/client ownership), demo restart, car/holder, nested attachments, map/task and multi-level teardown before shipping. No build or runtime test run.
- Removed level.geom full-file CRC scan, m_level_geom_crc32 and corresponding field from M_CREATE_PLAYER_STATE on both peers. Level name/version loading checks and connection acceptance remain; geometry consistency is no longer verified by this obsolete handshake. Keep client/server content matched.
- Removed obsolete in-process Viewer remote transport: CLevel RemoteLevel/RemoteClientID/RemoteServerEndpoint/UseLocalTransport, RemoteSmartZone proxy, borrowed ALife and cross-context Lua wrappers. Linked Viewer client role and pair-start are explicitly disabled pending the single-server multi-level redesign; standalone/server Viewer paths remain and require testing. Connection uses the ordinary transport or host local AttachClient, stores validated server options, and only enables frame network processing after game_configured (the user's stage change). Release builds now log the one-time connection handshake, profile, spawn count, config-finished and client-ready; no per-frame logging.
- Removed the redundant postponed network-event queue. ProcessGameEvents leaves the next FIFO event in game_events until its spawn is ready or the frame budget permits it. The 12 ms gameplay budget remains; initial loading and explicit pre-transition/save drain are unlimited but still check IsSpawnReady. Removed unused precache budget console variable; Viewer diagnostic now reports the actual queue size. Verify destroy followed by same-ID respawn, ordered attachments and initial loading.
- Keep network demo recording/playback. Moved the class-member fragment Level_network_Demo.h directly into Level.h; implementation stays in Level_network_Demo.cpp. Validate demo playback against the new connection flow and packet formats later; old demos may be incompatible. The camera demo recorder is separate.

### Gameplay replication (2026-12-31)
- Actor follow-up: reset movement interpolation on spawn, retain native CSE-compatible packet order; local cutscene/GodMode flags no longer affect remote players and statistics manager belongs to the local actor. Audit remaining actor save/load HUD and quick-slot access for remote actors.
- Native quest/map snapshots: initial guest receives map locations before task objectives; subsequent reliable snapshots are sent only when serialized state changes, at the existing one-second world-update cadence. Client imports authoritative objective state without rewards or Lua task callbacks. Local actor and personal/relation markers remain local. Retain distinct task owners for duplicate location IDs and clear stale cached pointers. Snapshot over 512 KiB rejected instead of partial import; add batching if large mod registries exceed transport limit. Verify reconnect, quest state changes, map TTL and marker removal.
- Environment: append host cycle/effect and descriptor pair to existing game-time packets (initial configuration and one-second update). Cache the snapshot on the main thread, read it under a short mutex on the network thread. Replay native weather FX using host start descriptors/time/factor/remaining duration to avoid selecting different copied transition frames on late join. Guest does not independently switch cycles/effects after import; local visual overrides are not synchronized. Test time rollover, weather transition, late join, save/load, dedicated host; individual lightning/ambient events still not synchronized.
