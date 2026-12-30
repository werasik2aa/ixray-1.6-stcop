# IX-Ray 1.6 STCOP — технический аудит


Версия исходного HTML-аудита: **26**, 30.12.2026. Ветка cleanup на базе develop, HEAD `3bf927ce477f1fdc44064c9f19cb49cb99fb1677`. База сравнения: `75086d14067c2a4c2466d56c8c4755e426a5694f`.


**Только аудит.** Не менять исходники без согласования пакета работ. P0: завершить миграцию ID u16 → u32. Три ранние изменения `src/xrCore/xr_trims.cpp`, `src/xrEngine/string_table.cpp`, `src/xrEngine/string_table.h` уже есть в рабочем дереве; не терять и не сбрасывать. Избегать массовых правок по имени, учитывать Windows/Linux, dedicated, editor/utils. Не читать и не править Lua в этой задаче; не расширять сравнение на OpenXRay без согласования.


Markdown включает дорожную карту, вручную разобранные цепочки, контекст, небольшие таблицы, сводки и примеры. Большие сырые списки кандидатов, AST-тела и JavaScript для фильтрации остаются в исходном `ixray-audit-2023.html`; не выдавать кандидатов за подтверждённые дефекты. Статический аудит, не runtime-профилирование.



## Состояние реализации cleanup — 30.12.2026

Основа аудита ниже сохранена как снимок до исправлений. На момент этой записи локальная ветка cleanup содержит **76 локальных коммитов после develop**, последний `0e2c6705f`. Push, сборка и запуск тестов не выполнялись по договорённости; проверки только статические.

| Пакет | Состояние |
|---|---|
| A — ID и форматы | Переведены основные runtime object ID, чтение старых spawn/STATE/UPDATE с сохранением legacy-конвертации и явным `r/w_object_id`. Старый планировщик с упакованными 16-битными ID отключён `USE_OLD_OBJECT_PLANNER=0`; его отдельный формат не переписан. |
| B — ALife / lifecycle | Parent-first spawn, восстановление children / ID_Parent, удаление CollectChildrenTree, единый физический UPDATE; явные отписки от debug rendering и callback еды/детектора, двусторонняя связь обработчика ввода. |
| C — сеть | Удалён прокси get_entity_from_eid, одноразовые ent_name_safe / ReplaceOwnershipHeader, устранено переполнение счётчика syncQueue; файловые чанки копируются напрямую. Переход от отдельного потока sync к одной пробе с callback **остаётся отложенным до согласованной проверки подключения**; протокол сохранён. |
| D — actor / HUD | Один глобальный actor, ограничение локального HUD; устранён кэш m_ownerActor, проверка локальной камеры при рендере водителя сохранена. |
| E — строки / конфиги | Исправлены повторные копирования, wide strdup, буферы консоли, LTX recovery и размер значения; устранена мутация interned strings. |
| F — память | Ограничен пул пакетов, устранены описанные конкретные проблемы callback/alloca в передаче файлов. Остальные динамические выделения — проверять по контракту, не удалять механически. |
| G — AI | Исправлены hierarchy/squad lookup и регистрация, nearest-vertex, восстановление пути, лишние lambda и повторные проверки item usefulness. Исправлено направление CDangerManager::evaluate/do_evaluate в узком коммите 3e9404632; формула оценки и item/enemy dispatch не менялись. Проверка AI ещё не выполнена. |
| H — UI | Повторный PDA XML и часть лишних циклов устранены; полная проверка визуального поведения нужна после сборки. |
| I — render | Добавлен D3D11 fallback на FL10.0 и старый runtime без FL11.1; ошибки создания устройства не игнорируются. Фактическая совместимость старого GPU требует проверки; отдельный DX9-рендер не добавлен. |
| J — структура | Удалено 13 пустых исходников; 35 + 88 пар небольших/средних inline-файлов объединены, game_graph serialization вынесена в cpp. Шаблоны и зависимые крупные заголовки не переносились автоматически. |
| K — мелкие дубли | Убраны dead branches, дубли вычислений и одноразовые helper; аптечки определяются по CLSID, проверки конечности float/vector унифицированы, режим ног водителя использует один enum. Остальные лексические кандидаты не считаются дефектами без проверки. |

Следующие шаги: проверить оставшиеся подтверждённые места из аудита, затем (после согласия на сборку) запустить CMake/MSVC и проверки совместимости старых spawn/save, multiplayer connect/disconnect, AI, renderer и editor. Полная синхронизация оффлайн ALife через сеть — отдельная будущая задача, не часть текущего cleanup.

### Дополнение к текущему состоянию

- ID: дополнительные семь коммитов с `r_object_id()/w_object_id()` вместо пакетных `<< / >>` и остатками фиксированных ID в подтверждённых местах. Форматы legacy сохранены. Удалены неиспользуемые объявления ALife, устранены повторные actor/control entity lookup с null-safe `smart_cast`. Не механически менять индексы вершин, bones, ClientID или длины пакетов.
- Форматирование: `a35613743` — 4129 исходников движка; настройки .clang-format и .editorconfig возвращены к прежним значениям; без форматирования SDK, plugins, utils, tests и сторонних библиотек. `git diff --check` и `git diff -w --ignore-blank-lines -- src` прошли, проверка токенов выполнена; полноценной компиляции не было.
- `0b15ac731` — по отдельному запросу удалён устаревший STLport iostream proxy из mp_balancer, заголовок tools.hpp с единственным вызываемым разбором перенесён в statistics_collector.cpp с сохранением поведения. CMake собирает исходники через glob; ссылок на удалённые файлы/функции не осталось.
- Сеть — отложено: `game_sv_Single::OnPlayerConnect` в IX-Ray совмещает ожидание готовности actor, создание actor и привязку клиента; `Update` повторно входит в весь обработчик, включая inherited и запрос синхронизации. В clean_sync эти роли разделены на `OnPlayerConnect`, `GetPlayer`, `SpawnPlayer`, предусмотрен возврат существующего игрока. Не менять до проверки руководителем сетевой стадии, как и syncSamples/Steam.
- AI/физика — отложено: `AllowPassage` (`d71958d04`, Drombeys) после застревания и неудачного обхода временно отключает столкновения двух NPC. Реализации есть в ODE и Box3D, это не пустая функция; оценивать отдельно после проверки AI и физики.
- Мультилокация: `LevelDesc.Parallel` относится к параллельным Viewer-сессиям. ALife registry выбирает текущую карту по actor; подтверждения полноценной кооперативной мультилокации нет. `m_actor` есть и в clean_sync.

### Продолжение очистки (18:05)

- `3b9700ab4`: удалён PIItem, 144 файла, сохранён pointer-const и существующие сигнатуры; поиск по src не находит PIItem.
- `85061a0c7`: создание UI-ячеек допускает отсутствующий предмет; копии списков очищаются до сортировки, проверены вызовы MP-магазина и quick slots; неисправный visual не разыменовывается.
- `bbf6ee584`, `0cf6e45be`: упрощены GetHUDmode / GetHUDSoundMode и условия анимаций; удалены 106 проверенных лишних this->, при затенении имён корректно переименованы локальные переменные. Шаблоны не тронуты.
- `0e2c6705f`: FindItem использует отсортированный реестр CLASS_ID и проверяет точное совпадение во всех конфигурациях; вычищены повторные проверки и мёртвые debug-строки.
- Маркер `MPFutWerasik:` в сообщениях локальных коммитов: `d14bba8f2`, `ab69a03ec`, `8d4f19afd`, `b7d4c99f8`. Позднее переносить и проверять эти изменения отдельно для сетевой стадии; `eCEZoom` оставлен в индивидуальной симуляции камеры, глобальные FOV/HUD ограничены отображаемым актёром. Eat/ClientEat остаются разными путями, протокол не изменён. Принудительное ускорение anm_show/anm_hide в MP остаётся вопросом будущей сетевой проверки.
- Проверки статические: diff --check, поиск оставшихся ссылок, сверка сигнатур и условий. Полная сборка Windows/Linux, multiplayer и воспроизведение UI не выполнялись.

### Остатки AI, Core и мелкая очистка (18:31)

- `28a353eb6`: устранены повторные выделения памяти при выборе звука и hit, объединены проходы масок визуальной памяти.
- `6b562ddf8`: AST-проверенная очистка лишних `;` (601 файл). Обязательные терминаторы классов/структур, for, do/while и lambda сохранены; сборка будет после cleanup.
- `9263b38eb`, `680f8805b`, `787a4912d`: проверка длины форматированного лога до копирования, сокращение копий имён/путей, повторных поисков INI. Сравнение `shared_str == shared_str` дешёвое; при `const char*` оставлен `xr_strcmp` без интернирования временной строки.
- `a1e01a567`, `1d96a4a90`: регистрация NPC в группах и маски памяти, удаление всех устаревших UI-маркеров с освобождением памяти.
- `d414a15fe`: параметры входных ID в restrictor не перекрывают `out_restrictions()` и `in_restrictions()`; логика сохранена.
- `ab65fc0a6`: применена узкая проверка кадра родителя в `CObjectList::SingleUpdate()` по AT-Monolith `9a7e4a7`. Рендер AT не переносить; секторный алгоритм IX-Ray оставить. Более широкие AT оптимизации AI/ALife (`5c60125`) разбирать выборочно, не затрагивать third party.
- 86 локальных коммитов после develop до этого документального коммита; push, сборка и тесты не выполнялись. Рабочее дерево проверено статически.

### Выборочная адаптация оптимизаций AT (пункт 2)

- `12e9c7532` (AT `40a133e`): один `try_emplace` вместо повторного поиска; массив `max_id + 1` не переносить, учитывая 32-битные ID. Вторичные индексы IX-Ray сохранены.
- `92b3b8497`: safe-map iterator — один поиск, очистка не владеющего реестра без повторных поисков, пропуск таймера при выключенном лимите времени; счётчик/порядок работы сохранены.
- `d28200335` (AT `5c60125`): не пересобирать одинаковые списки зрения; пакетное удаление ушедших объектов, исправлен индекс `seen[i]` из другого списка `diff`. Сохранены собственные правила attention, locks и лучи IX-Ray.
- `f5e097f70` (AT `0655164`): единая маска отряда/видимости и отсутствие повторного фильтра; собственные правила монстров и fictitious сохранены.
- `323069e3a`: инициализация времени первого vision update; интервалы не менялись.
- `9282ff86a` (сравнение AT `82ac4e2`): в IX-Ray уже используется std::filesystem, Windows-специфичный обход не переносить; удалены неиспользуемый старый пробник и повторный поиск папки.
- Не перенесены: QoS для smart-terrain, задержки и ray budgets, кэши Lua/AI/индексов AT, переработка потокового планировщика, рендер, сетевой код, SDK и third party. Различия контрактов/параллельности требуют профилирования и реального теста перед изменением. Частоту AI отдельно подбирать после базового замера, не выдавать смену поведения за измеренный рост FPS.
- Статически проверен diff. 93 локальных коммита до документации, сборка и тесты не запускались, push отсутствует.

### Финальная проверка ID, Lua callback и владения объектами

- `f01ae4e04`, `ddc338681`, `4617a2e33`, `8cb711fbc`: кэш успешно разрешённых Lua-функций на уровне конкретного CScriptEngine, без кэша результатов и сырых new/delete. Очищается перед VM reinit, при unload, уничтожении и загрузке модулей. Проверенные вызовы игры, PDA/UI и smart cover используют кэш; динамические имена и разовые диалоги не переводить автоматически. Runtime-проверка перезагрузок обязательна.
- `de421e0d5`, `e0f78c172`, `bf2c2e2b8`: исправлена группировка NPC по цели без копирования вектора чужой группы; одноэлементные map заменены векторами; проверка лидера до перебора живых; переборы целей/команд используют ссылки. Алгоритм выбора позиций в ProcessIdle сохранён; swap/pop после отдельных сортировок может нарушать порядок, требует отдельного рассмотрения.
- `6aa871cbb`, `0590a9447`: освобождение всех corpse locks по remove_links, рекурсивная очистка состояний еды, безопасное завершение при исчезновении цели, сброс EatedCorpse в net_Relcase.
- `c544ba907`: не читать UPDATE после отказа Spawn_Read; остановить загрузку с диагностикой, освободить непривязанные сущности и буфер. Метаданные невалидного сохранения обрабатывают nullptr. Сохранён один и тот же формат SPAWN/STATE/UPDATE и политика вызывающего кода.
- `e8660d07d`: четыре чтения ранее u32 заменены r_object_id без изменения протокола. Пороговые версии 130/134, invalid sentinel и parent-first восстановление проверены статически. Legacy planner выключен, фабричные ограничения ID >= 65535 оставлены до проверки редактора; SDK не менять в этом пакете.
- Открытый кандидат: CustomDevice.cpp:365 callback анимации с raw this; требуется подтвердить отмену именно этой анимации при уничтожении. Не выдавать за подтверждённый UAF. Сборка Windows/Linux, тесты загрузки старых и новых сохранений, NPC, Lua VM и сетевое подключение не запускались; push отсутствует.

### Отложенные задачи сетевой стадии (MPFutWerasik), 19:28

- **GE_WPN_UPDATE_AMMO (P1/P2).** `WeaponMagazined.cpp:52,955,1078,1218,3825`, `Weapon.cpp:1494–1598`, `WeaponAmmo.cpp:240–255`, `xrServer.cpp:2988`. В IX-Ray событие синхронизирует количество патронов в изменённых коробках, а для поштучной зарядки дополнительно передаёт тип/количество магазина и патронника. Коммиты `63283021f`, `9800724b8`, `ddc8c86ad`. Эти состояния уже присутствуют в штатных net_Export/net_Import, но нынешний импорт магазина пропускает eFire/eFire2/eSwitch/eReload; SyncReloadAmmo также обновляет серверное a_elapsed. В AT-Monolith origin/clean_sync (`4473278d8`) GE_WPN_UPDATE_AMMO отсутствует: net_Import применяет корректный тип/количество без этого специального события. Перед удалением проверить весь контракт владения, relevancy и штатного обновления CSE/клиентских объектов, исправить источник рассинхронизации, затем убрать дублирующее событие, его отправки, ShotgunLoadState/SyncReloadAmmo и ненужную обработку сервера. Проверить игровые сценарии: обычная и поштучная перезарядка, разрядка, смена типа патронов, пустые коробки, патронник, повторное подключение; не удалять GE_WPN_UNLOAD_AMMO как команду действия автоматически. Если событие временно сохраняется, проверить u32 count против u16 индекса и границы чтения, заменить запись ID через operator<< на w_object_id. До сетевого этапа исходники не менять.

- **game_sv_single (P1/P2).** Сверить IX-Ray `game_sv_Single::OnPlayerConnect` (game_sv_single.cpp:37) и цепочку OnPlayerConnectFinished, Perform_connect_spawn, ALife/ID_Parent с AT-Monolith origin/clean_sync (`4473278d8`, game_sv_single.cpp:127,314). Взять компактную схему регистрации игрока, parent-first спавна и передачи нужных ALife-данных; не наслоить её на существующие независимые remote-SP/FreeMP/viewer пути. Сначала определить контракт подключения, затем адаптировать, не копируя старые форматы пакетов и не ломая IX-Ray renderer/editor. Проверка: хост, новый клиент, повторное подключение, корректный порядок родитель/дети и отсутствие дубликатов actor/entity.

- **Actor() → фактический владелец/исполнитель действия (P1/P2).** Провести отдельный аудит действий и executors (inventory/object actions, AI/evaluators, взаимодействие, HUD и callbacks): Actor() / g_actor обозначают локального или текущего актёра, а не обязательно субъекта действия. Когда операция выполняется над предметом, использовать его реального владельца (H_Parent(), cast_actor()/cast_inventory_owner() после проверки), при наличии переданного executor/owner использовать именно его; для вложенных предметов проверить контракт корневого владельца. Не глобальная замена Actor() на H_Parent(): UI, камера, локальный ввод и эффекты остаются у локального/наблюдаемого игрока, модель состояния — у соответствующего владельца. Удалять дублирующие m_ownerActor/ActorAuthority/IsActorOwner лишь после проверки равнозначности и срока жизни; сохранить ParentIsActor()/GetHudOwner() там, где они имеют нужный контракт. Проверить NPC, локального и удалённого игроков, предмет без родителя, переход владения, уничтожение, spectator/dedicated. Использовать ранее отмеченные MPFutWerasik-коммиты как вход для сетевой стадии, а не второй слой логики.

- Последние локальные задачи cleanup: `f3a7b28c2`, `74cd34758` — явная сериализация ID и обработка каждой записи движения артефактов; `745a50592` — владение monster squads; `195ca8af1` — проверка объектов ownership; `007d97ef2` — объединение ветвей switch без смены формата пакетов. Сборка, runtime-тесты и push не выполнялись.

#### Остальные пункты, перенесённые из предыдущего аудита в сетевую стадию

| Задача | Что осталось, а что уже сделано |
|---|---|
| Steam/GNS и синхронизация времени | `BaseClient.cpp` / `SteamNetClient.cpp` / `Level_network.cpp`: убрать legacy syncSamples/отдельный client_sync_thread после сверки с clean_sync; Steam RTT не заменяет серверное смещение времени. В clean_sync используется неблокирующее накопление проб. Исправлен только выход syncQueue за 512 (`f9d254bd7`); отмена, дедлайн, disconnect, согласование clock offset и транспортная архитектура отложены. |
| Ожидания и пакеты | Проверить Sleep(1/5), ожидание подключения, map sync, загрузку, обработку disconnect и повторного подключения; заменить polling на неблокирующие состояния там, где сохраняется прокачка транспорта. Не трогать осмысленные deferred events. Свести избыточные OnClient()/OnServer()/Server к проверке роли именно того Level, учитывая demo, dedicated и Viewer. |
| Подключение / ALife / children | Parent-first и обратные children уже восстановлены (`908d4f8cc`, `9ec8c9d9e`), CollectChildrenTree и повторное восстановление убраны. Остались полноценная схема connect из clean_sync, выбор нужного объёма offline ALife на клиенте, батчи M_SV_SPAWNS и M_SPAWN_OFFLINE при необходимости, проверка CSE_Temporary и spectator без лишних сетевых сущностей. Не считать Viewer-мультилокацию готовым кооперативом. |
| Ownership / события | Аудит `TestObjectValidOnSvClient`, оставшихся проверок владения и передач ID; сверить серверные ownership take/reject и trade с клиентскими обработчиками. get_entity_from_eid/ReplaceOwnershipHeader уже удалены; `195ca8af1` проверяет входящие объекты. Проверить корректность восстановления старого/нового SPAWN/STATE/UPDATE при подключении, ID >= 65535 и legacy sentinel; не переписывать уже исправленные ID повторно. |
| Предметы, Eat / ClientEat, автомобиль | Eat и ClientEat сохраняют разные контракты; проверить, кто инициирует действие, кто применяет его и кто принимает подтверждение, устранить повторную обработку. В машине различить фактического водителя/пассажира, сетевого владельца (CSE Owner / m_net_owner) и текущую камеру; пересмотреть IsLocalDriver, H_Parent, Owner/H_Driver и смену seat. Не заменять роль водителя глухим глобальным Actor(). |
| HUD, камеры и анимации | Проверить g_player_hud, near-wall/движение HUD, камеру и анимации чужих актёров/NPC; симуляция и эффекты для реального владельца, отображение только в соответствующем локальном viewport. Оставить eCEZoom индивидуальному состоянию камеры, проверить принудительные скорости anm_show/anm_hide в MP. Не смешивать сетевое владение с IsMyCamera/CurrentControlEntity. |
| Коммиты для переноса и проверки | `d14bba8f2` — владелец condition/material/camera effects; `ab69a03ec` — изоляция remote actor camera; `8d4f19afd` — UI использования предмета по владельцу; `b7d4c99f8` — анимация по фактическому владельцу. Это уже сделанные локальные правки с меткой MPFutWerasik, не четыре новые задачи. Проверить вместе после согласования сетевой архитектуры. |

Сетевые изменения не включать автоматически в текущую стадию очистки. Проверки на двух клиентах, dedicated, reconnect и старых/новых сохранениях остаются обязательными; сборка пока отложена.

## Содержание


- [ПАКЕТЫ / ROADMAP](#roadmap)

- [P0–P3](#priority)

- [P0: u16 / u32 & Masks](#ids32)

- [Squad / loops / Spectator](#squadloops)

- [Memory / lifetime](#memoryaudit)

- [GPU probe / network wait](#rendernetwork)

- [String copies / shared_str](#stringcopies)

- [Evaluate / dead branches](#evaluators)

- [Lambda / graph / build](#lambdaaudit)

- [Loops / XML](#loopaudit)

- [Object lookup / loops](#lookup)

- [Eat / Car / HUD / offsets](#interactionaudit)

- [Подтверждённые примеры](#manual)

- [Глобалы и секции](#state)

- [Actor / Owner / Authority](#ownership)

- [OnServer / OnClient / API](#netapi)

- [Null / повторные cast](#casts)

- [Shared string copy](#copyexact)

- [Inline headers / file layout](#inlineaudit)

- [Named namespace / masks](#headernames)

- [Все namespace](#namespaces)

- [Короткие функции и проверки](#functions)

- [Logic matches](#logicgroups)

- [Raw groups: Совпадения имён / тел](#groups)

- [Semicolon / empty statements](#semicoloncheck)


<a id="roadmap"></a>


## Пакеты работ вместо тысяч мелких задач

Это порядок интеграции и группировка по общим изменениям/тестам, не обещание выполнять каждый пункт по отдельности. Найденные дефекты P0/P1 внутри пакета делать раньше косметики. Никакой правки исходников до согласования. Не приписывать автора по форме кода. Зависимости ниже — между пакетами, а не между всеми мелкими замечаниями.

### Как сократить календарное время

**Волна 1 (сразу после baseline):** A как главный блокер; параллельно независимые J (структура файлов), E (строки/INI), F (Core memory), I (рендер), H (UI/XML), и независимые небольшие исправления G. Если меняются одни файлы — один хозяин пакета или дождаться merge; не мешать косметику с функциональной правкой. J лучше в самостоятельном раннем диффе, чтобы переносы файлов не засоряли ID/ALife review; P0 не ждать стиля. **Волна 2:** B и D по модульным границам, затем C при согласованном контракте. **Волна 3:** G/H остатки performance, K оставшиеся однотипные дубли; только доказанные места. Не переносить весь audit raw list в issue tracker.
Перед работой: зафиксировать базовый commit, отдельно учитывать три прежние незакоммиченные правки xr_trims/string_table (не сбрасывать), получить базовую сборку и набор минимальных сценариев. Согласовать scope пакета и тесты, делать один review по пакету, а не одобрение каждого файла. Сроки обозначены относительной сложностью, не выдуманы человеко-часы.

### A — ID и протокол (P0)

**Объём:** крупный; первым · **Зависит:** —
Один контракт ALife::_OBJECT_ID / INVALID_OBJECT_ID; пакеты, save/spawn, физика, cache, Car, bit masks и legacy compatibility. Пара read/write в одном патче. Не расширять индексы графа, event opcode или occupancy masks только потому, что u16.
**Готово, когда:** IDs 65534/65535/65536/0xffffffff; совместимость старого spawn, сериализация туда-обратно, сеть/физика/сохранения.
[ID / masks](#ids32) · [Header/masks](#headernames) · [Eat/Car/HUD](#interactionaudit)

### B — Владение, ALife и lifecycle (P1)

**Объём:** крупный; после A · **Зависит:** A
ID_Parent/children как один контракт с обратным индексом; Perform_reject/destroy, CollectChildrenTree, save/offline и три add_offline, временные объекты, callback lifetime. Сначала дефекты null/бесконечный цикл, затем устранение повторных путей без потери вложенности. Не вводить CSE_Dummy.
**Готово, когда:** Уничтожение отсутствующего ребёнка завершается; 2+ уровня вложенности, attach/detach, reparent, NPC offline/online, временный CSE, save/load, net_Relcase — никаких потерянных дочерних ID.
[Squads / ALife / join](#squadloops) · [Memory/lifetime](#memoryaudit) · [Lookup](#lookup) · [Eat/Car/HUD](#interactionaudit)

### C — Подключение, спавн и транспорт (P1/P2)

**Объём:** крупный; после A/B · **Зависит:** A, B
Один connect path, per-client traversal state вместо O(N²), player spawn, spectator и FreeMP/remote SP. Уточнить нужен ли полный ALife mirror: clean_sync как референс, не перенос вслепую. Очередь 512→513, bounded waits, thread cleanup, совместимость direct IP/Steam. Нулевой syncSamples не считать багом сам по себе.
**Готово, когда:** Хост и второй клиент, reconnect, parent-first, большие наборы entities, разрыв/timeout, dedicated, save/load; для полного offline mirror отдельно capacity и permission модели.
[Squads / ALife / join](#squadloops) · [GPU/network](#rendernetwork) · [Network API](#netapi)

### D — Реестр актёра, authority и HUD (P1/P2)

**Объём:** крупный; зависимость от Core ID · **Зависит:** A; согласовать с B/C
Одно значение локального/управляемого/наблюдаемого актёра на соответствующий контекст, не один global на все viewer. Наследованные ParentIsActor/GetHudOwner вместо повторных проверок, owner/cache, OnClient/OnServer/Server, Eat vs ClientEat и car owner. Убрать тонкие хелперы только при равных контрактах.
**Готово, когда:** Одиночка, local/remote actor, spectator, смена текущего view, AI и dedicated, вход/выход из машины, inventory ownership. Не менять порядок сетевых событий.
[Actor globals](#state) · [Ownership](#ownership) · [Network API](#netapi) · [Cast/null](#casts) · [Eat/Car/HUD](#interactionaudit)

### E — Конфиг, строки и файловые ресурсы (P1/P2)

**Объём:** средний; отдельно · **Зависит:** —
XR_ini, LocatorAPI, Console, shared_str/xr_string, strdup и повторные копии; сначала повреждение памяти, interned mutations, buffers/quote parsing. Потом убрать лишние конверсии и повторное сканирование. Существующие string_table и xr_trims правки отдельно фиксировать перед изменениями.
**Готово, когда:** INI однострочные/многострочные, незакрытые кавычки, 4095/4096, escape, ошибки, shared_str lifetime, локализация, консоль, файловые пути Windows/Linux.
[Strings/INI](#stringcopies) · [Copies](#copyexact) · [Memory/lifetime](#memoryaudit) · [Loops/XML](#loopaudit)

### F — Память, allocator и callback (P1/P2)

**Объём:** средний; отдельно по модулям · **Зависит:** — (callback общего gameplay согласовать с B)
malloc/new/delete/xr_delete, выделения в циклах и packet pool, alloca, утечки и dangling callbacks. Не заменять профилировочный allocator рекурсивным. Отдельно размер и копирование wchar, буферы console. Не трогать third-party.
**Готово, когда:** ASan/UBSan где доступно, повторные allocate/copy/move/destroy и callback removal, controlled disconnect, teardown; тест на утечку и OOB.
[Memory/lifetime](#memoryaudit) · [GPU/network](#rendernetwork) · [Loops/XML](#loopaudit)

### G — AI, squads, поиск и hot loops (P1/P2)

**Объём:** средний/крупный; по AI подсистеме · **Зависит:** A, B для ID/ownership; независимые алгоритмы можно раньше
Seniority/MonsterSquadManager, nullable lookups, пустые группы, shared memory, evaluator, pathfinding и graph traversal. Ищем дорогие операции в циклах с неизменными данными; heap/top-K/кеш только при измеримой выгоде и прежней семантике. Проверить attacker/defender, SearchNearestVertex result, debugger selected sound.
**Готово, когда:** CPU профиль/синтетические N объектов, корректный path/nearest/budget, AI живой и умерший, смена группы, teardown/leader. Детерминированный результат до/после.
[Squads / ALife / join](#squadloops) · [Lambda/graph/build](#lambdaaudit) · [Evaluators](#evaluators) · [Lookup](#lookup) · [Loops/XML](#loopaudit)

### H — UI, XML и повторный рендеринг (P1/P2)

**Объём:** средний; независимо от A при отсутствии ID изменений · **Зависит:** —; HUD owner согласовать с D
PDA CUIXml два разбора на контакт, UICharacterInfo, log item, XML iteration, повторные данные visual memory, actor aura top-2 и повторные обновления. Применять один существующий layout/объект, сохранить local root, lifespan и порядок UI.
**Готово, когда:** Скриншоты/функциональность PDA, repeated refresh, разное число контактов, очистка invalid UI entries, измерение CPU/allocations.
[Loops/XML](#loopaudit) · [Squads / ALife / join](#squadloops)

### I — Render capabilities и платформы (P1/P2)

**Объём:** крупный; независимо по рендеру · **Зависит:** —
CreateD3D11 failure handling, feature-level table, GPU probe. Отключить unsupported эффекты, а не писать несколько рендеров; исследовать FL10.x/9.x, вернуть старый backend только если обязательное не реализуемо. CMake Linux/DXVK/macOS Android и editor.
**Готово, когда:** Чистые configure/build MSVC/Clang и целевые платформы; no device/failed create; hardware smoke FL10/11, dedicated no render. Время компиляции и загрузки.
[GPU/network](#rendernetwork) · [Lambda/graph/build](#lambdaaudit)

### J — Структурная уборка файлов и заголовков (P3)

**Объём:** быстрый/средний; независимая волна · **Зависит:** —; после фиксации исходной сборки
Пустые .cpp/.h, include-only кандидаты после проверки регистрации/PCH; мелкие _inline.h объединить с классом, крупные non-template в существующий .cpp, templates/ICF/ABI оставить при необходимости. Сразу с этим убрать пустые инструкции и лишние ;, поправить include/CMake/VS references. Не трогать классы, функциональность и public ABI без причины.
**Готово, когда:** Каждый удаляемый файл действительно не нужен ни одной цели; clean + incremental builds game/editor/utils/server, Linux/Windows; отсутствие unresolved symbols и ODR.
[Inline layout](#inlineaudit) · [Semicolons](#semicoloncheck) · [Lambda/graph/build](#lambdaaudit)

### K — Мелкие дубли и форма кода (P3/P2)

**Объём:** средний; набор однотипных правок · **Зависит:** J или отдельные модули; пересечения с D/E/G/H отложить
Одинаковые тела реально сравнивать (не имя); one-line passthrough, лишние namespace, local lambda, бессмысленные _safe wrapper, магические константы не-ID, постоянные ветки, проверка redundant cast/lookup. По классу/модулю одним diff, сохранить перегрузки/виртуальность/смыслы. Не плодить универсальный helper ради одного совпадения.
**Готово, когда:** Парность поведения на тестах, C++ overload/ABI, все call sites; интерфейс становится меньше. Обязательная ручная проверка ложных срабатываний AST.
[Short functions](#functions) · [Raw matches](#groups) · [Logic matches](#logicgroups) · [Namespaces](#namespaces) · [Header/masks](#headernames) · [Cast/null](#casts) · [Copies](#copyexact) · [Verified examples](#manual) · [Evaluators](#evaluators)

**Условие остановки:** закрывать только реально подтверждённую причину/контракт; неподтверждённые regex/AST совпадения остаются кандидатами. Не начинать глобальную перепись, Lua или OpenXRay без отдельного решения. После каждой merge wave обновить audit, пересобрать затронутые цели и проверить P0/P1. Сохранить возможность отката каждого пакета независимо.


<a id="priority"></a>


## P0–P3

**Практический план:** [11 групп работ с зависимостями и критериями готовности](#roadmap).

## Очередь аудита по приоритетам

Порядок исправлений, а не список на массовое удаление. P0 — целостность ID/протокола; P1 — дефекты или серьёзные риски; P2 — упрощение/производительность после проверки семантики; P3 — стиль и инвентаризация. Исходники не менять без согласования.

### P0 — блокирующие

[Миграция u16 → u32](#ids32): Car/CarWeapon сетевой формат, физические ID, реестры, sentinels, cache, legacy planner. Сначала типы и совместимость read/write, затем тесты ID 65535, 65536, INVALID_OBJECT_ID.

### P1 — корректность

[Memory / lifetime](#memoryaudit) | [GPU / network wait](#rendernetwork): неинициализированный FL, проигнорированный отказ CreateD3D11; нулевые syncSamples, очередь 512→513, ожидание без дедлайна, гонки.
[Строки / INI](#stringcopies): переполнение при сохранении, незакрытые кавычки, мутация interned string, CCC_String capacity.
[Evaluator](#evaluators): латентная рекурсия, nullptr; [Lambda / graph](#lambdaaudit) | [Loops / XML](#loopaudit) | [Object lookup](#lookup): defender вместо attacker; [Actor state](#ownership): устаревшие глобалы. [Eat / Car / HUD](#interactionaudit): проверить границы client/server и локальной камеры.

### P2 — архитектура и цена операций

[Actor global / секции](#state) · [OnServer / OnClient](#netapi) · [cast / null](#casts) · [shared_str → xr_string → c_str](#copyexact) · [общая проверка конечности](#headernames). Доказанные дубли в [ручных примерах](#manual) отдельно от лексических кандидатов.

### P3 — стиль и непроверенные кандидаты

[Inline headers](#inlineaudit) | [анонимные namespace](#namespaces) · [именованные namespace в заголовках](#headernames) · [короткие функции](#functions) · [совпадения имён / тел](#logicgroups). Не удалять namespace или helper только за форму/имя. Не выводить авторство ИИ из количества коммитов.


<a id="ids32"></a>


## Остатки миграции u16 → u32 и числовые маски физики

Контракт: src/xrEngine/AI/alife_space.h:43,57 — ALife::_OBJECT_ID = u32, INVALID_OBJECT_ID = 0xFFFFFFFF. CObject::ID() (xr_object.h:168) и CPhysicsShellHolder::ObjectID() (PhysicsShellHolder.h:144) возвращают этот тип. Коммит d24a49f1f (2026-02-18) прямо называется «Replace all u16, 0xffff and u16(-1) with ALife namespace type and constant». В u32 ID 65535 может быть обычным ID; сужение до u16 превращает 65536 в 0 и 70000 в 4464. Это статическое доказательство потери битов, не утверждение о воспроизведённом в игре сбое. Не менять код без отдельного согласования.

#### Высокий приоритет: физика Полная цепочка ContactObjectId / PassageObjectId

```cpp
u16 ContactObjectId = u16(-1);
u16 PassageObjectId = u16(-1);
ContactObjectId = Holder->ObjectID();
virtual u16 RecentContact() const;
virtual void AllowPassage(u16 ObjectId);
```

src/xrPhysics/IPHCharacter.h:26–27; ODE/PHAICharacter.h:9–16, .cpp:26–42,159; Box3D/B3Character.cpp:249–251,418,459,1611,2092–2104; src/xrGame/stalker_movement_manager_obstacles.h:104, .cpp:257–286. ID сужается при записи Holder->ObjectID(), интерфейс и потребитель тоже u16. Совпадение младших 16 бит двух разных объектов может привести к ложному результату проверки контакта, ID 65535 неотличим от старого sentinel. ODE — d71958d046 (2026-11-11, Drombeys), Box3D — 9f745d82e1 (2026-12-20, ForserX). Решение уровня аудита: согласовать все звенья по ALife::_OBJECT_ID, а не только заменить литерал. Проверки для будущей правки: 65534, 65535, 65536, 70000, 0xFFFFFFFF, обе реализации.

#### Высокий приоритет: сеть CCar::OnEvent — 4 чтения и 2 записи

```cpp
u16 id;
P.r_u16(id);
Reject.w_u16(u16(GO->ID()));
Reject.w_u16(u16(O->ID()));
```

Vehicles/Car/Car.cpp:5713,5718,5735,5742,5753,5774,5783. В активном обработчике событий владения и торговли используются узкие ID, но Actor_Events.cpp:53,59,119 читает ALife::_OBJECT_ID, а xrServer.cpp:3011 для GE_OWNERSHIP_REJECT читает P.r_u32(). Значит, несовместимость ширины подтверждена на пути Car → сервер. Выявлены 3 живых прямых вызова w_u16 с ID()/ObjectID()/parent_id() в xrGame/xrPhysics/xrEngine/xrServerEntities/xrCore (AST, комментарии исключены): две строки Car.cpp и CarWeapon.cpp:1537. Строка Car.cpp:5735 — 11228d8360 (Himeko5170, 2026-11-05). Не менять просто внешний cast: необходимо согласовать формат события, всех отправителей и получателей. Level_network_spawn.cpp:351, antigas.cpp:410, Actor_Events.cpp:174, GameObject.cpp:190–191 — закомментированные старые реализации, не активные ошибки.

#### Высокий приоритет CALifeObjectRegistry: проверка старого sentinel в u32

```cpp
// alife_object_registry.h:46
ALife::_OBJECT_ID ids[SIZE];
// alife_object_registry_inline.h:115
if (itc->second.ids[i] != 0xFFFF)
```

В header ячейки заполняются ALife::INVALID_OBJECT_ID (38,44,69), пустая ячейка пройдёт проверку != 0xFFFF, а валидный ID 65535 будет пропущен при поиске по имени. Commit e3ada76abe (Drombeys, 2026-09-28). Для этого массива использовать единую константу INVALID_OBJECT_ID.

#### Другие подтверждённые кандидаты Внутренние ID, не форматы файлов

- **inventory_item.h:303, Inventory.cpp:483, InventoryOwner.cpp:500–501, Actor.cpp:3510.** m_last_dropped_owner_id уже u32 и получает parent_id(), но по умолчанию/при сбросе 65535; проверяется u16(-1). Неверная классификация предмета при owner ID 65535. Проверить Lua-обработчики OnItemTake перед сменой sentinel.

- **Viewer/ViewerSession.h:642, .cpp:2523,2645–2677.** PendingArmWeaponId u16, принимает ID созданного серверного объекта и передаёт net_Find. Commit de117758c3 (wh1t3lord, 2026-11-27).

- **controller/controller_psy_hit.h:19, .cpp:175.** m_curent_actor_id имеет тип ALife::_OBJECT_ID и корректное начальное значение, но сбрасывается u16(-1); затем используется net_Find.

- **ai/monsters/burer/burer.cpp:674–683, burer.h:34.** CarId принимает ID() в u16, pushed_cars — vector<u16>. Коллизии младших битов разных машин.

- **Legacy/object_handler_planner_weapon.cpp:23,67, object_handler_planner_missile.cpp:21,38, object_handler_planner_inline.h:27–30.** u16 ID и упаковка пары в 32 бита через id0 << 16. Проверить, вызывается ли Legacy при отключении GOAP; при активном пути нужна миграция представления ключа, а не замена одной переменной.

#### Не путать с ошибкой 8 строк с hex в xrPhysics

- ODE/ContactValidity.h:10 — 0x7f800000u является маской экспоненты IEEE 754 для float; комментарий прямо объясняет проверку даже при предположении finite FP. Можно назвать маску, но не менять на ID и не механически заменять на isfinite без проверки fast-math.

- ODE/tri-colliderknoopc/dTriCylinder.cpp:884–885 — flags8, fl_engaged_s0 = 1<<3, iv0 0..2, flag & 0xff избыточно (все возможные значения 8,16,32); соседние fl_engaged_s1/2 = 1<<4/5. Это кандидат упрощения, не миграционный баг.

- ODE/PHIsland.h:21 — mask_static = 0xf, именованная маска четырёх бит; сохранять смысл, а не заменять всеми битами.

- ODE/dcylinder/dCylinder.cpp:19 и ODE/tri-colliderknoopc/dTriColliderCommon.h:25 — NUMC_MASK = 0xffff, число контактов, не object ID.

- Box3D/B3StaticGeometry.h:38 и B3World.cpp:49 — одинаковая константа смешивания хеша 0x9e3779b9u. Само число обосновано алгоритмом; повтор алгоритма можно проверить отдельно.

- ODE/PHAICharacter.cpp:189 — 0xffffffff цвет debug draw.

GameGraph::_GRAPH_ID остаётся u16 (xrEngine/AI/game_graph_space.h:16), поэтому PHDestroyable.cpp:146 и PHSkeleton.cpp:523 с m_tGraphID = 0xffff не доказанные остатки миграции. xrServer_Object_Base.cpp:215–217 и 233–235 записывает обе половины 32-битного ID; xrServer_Objects.h:226–227 проверяет ограничение старого формата. SelfTest/LevelSelfTests.cpp:2948–2961 проверяет преобразование старого u16 sentinel при чтении сохранений. Эти места не трогать только из-за числа. Цвета, индексы костей, слоты, material IDs и лимиты формата рассматриваются отдельно.

#### Архитектурный ориентир (не правка) AT-Monolith / clean_sync — семантическая сериализация ID

Пользователь указал AT-Monolith clean_sync как пример. В доступном локальном связанном репозитории AnomalyTogetherAOE, origin/clean_sync (4473278d820c6185f62e5a88d16ccce4499e3f55), подтверждены реализации NET_Packet::w_object_id(ALife::_OBJECT_ID) (src/xrCore/net_utils.h:195) и NET_Packet::r_object_id(ALife::_OBJECT_ID&) (NET_utils.cpp:166), которые используют sizeof(параметра). EXTENDED_STALKER_IDS выбирает typedef u16/u32 в src/xrServerEntities/alife_space.h:41–44. Переключение ширины на этапе сборки, не произвольное на уровне каждого пакета; обе стороны должны совпадать. В ветке 283 строки с w_object_id/r_object_id (лексический поиск, включая объявления). Указанный удалённый URL отдельно не открыт, сравнение с локальной веткой.
В IX-Ray уже есть части решения: SpawnWrite::ObjectID/SpawnRead::ObjectID (xrServer_Objects.h), зависящие от версии spawn и контролирующие переполнение; IReader::r_object_id (FS.h:215), переводящий legacy sentinel в u32; NET_Packet::operator<</>> для u32 через w_u32/r_u32 (net_utils.h:373,451). Но семантического w_object_id/r_object_id для текущего NET_Packet не обнаружено. Для будущего обсуждения: рассмотреть единый API для объектного ID и его парного чтения, не дублируя правила кодирования и не меняя текущий протокол/совместимость без проверки. Сырые u16 для костей, графов и слотов остаются отдельными типами. Пока это только запись аудита; не внедрять.

#### P0 — дополнительная находка DynamicAnomalyManager: ID зон и артефактов

DynamicAnomalies/DynamicAnomalyManager.h:46–47 хранит Zones/Artefacts в xr_vector<u16>; .cpp:270,808,846 добавляет Object->ID/Artefact->ID (ALife::_OBJECT_ID), 329–342 и 355 обходят u16 и ищут в ALife-реестре. Возможна потеря старших битов и обращение к неверному объекту при освобождении кластера. NearVertices и CDynGraphIndex могут представлять u16 graph IDs, их не менять механически. Самый высокий приоритет — завершить миграцию object ID, не переписывать до согласования.

#### P0 — реестры новостей и энциклопедии ALife registry / сохранения

```cpp
// alife_registry_container.h:26,28
using CGameNewsRegistry = CALifeAbstractRegistry<u16, GAME_NEWS_VECTOR>;
using CEncyclopediaRegistry = CALifeAbstractRegistry<u16, ARTICLE_VECTOR>;
// Actor_Network.cpp:581–582
encyclopedia_registry->registry().init(ID());
game_news_registry->registry().init(ID());
```

CALifeRegistryWrapper::init и holder_id — ALife::_OBJECT_ID; затем objects(id)/objects_local(id)/objects_ptr(id) в alife_registry_wrapper.h ищут/вставляют ключ типа _registry_type::OBJECT_REGISTRY. CALifeAbstractRegistry использует xr_map<_index_type,_data_type>; здесь ключ u16. При ID 65536 и выше возможна коллизия старших битов и чужие записи новостей/энциклопедии. alife_abstract_registry.cpp:40–55,138–146 отдельно сериализует u16 ключи. Миграция затрагивает тип, lookup и версию сохранения, не просто один typedef. Остальные реестры CGameTaskRegistry, CMapLocationRegistry, CActorStatisticRegistry инициализируются фиксированными 0/1 (GametaskManager.cpp:39, map_manager.cpp:144, actor_statistic_mgr.cpp:133), не доказанная ошибка только из-за u16.

#### P0 — ID в отложенном callback / контейнерах C++ runtime

- **Vehicles/Car/CarDoors.cpp:3188–3228.** thread_spawn передаёт полный ID() через size_t/void*, callback извлекает static_cast<u16>, затем net_Find. При ID выше 65535 ищет другой объект. Commit 2c3a892634 (ForserX, 2026-11-26). Отдельно проверить lifetime объекта/уровня в асинхронном вызове.

- **Level.h:62–85, Vehicles/Car/Car.cpp:830–857,1048,1842.** CarTraceStats::Entry::Id, Register/Unregister u16 принимают ID(), затем Publish вызывает Owner.Objects.net_Find. При IXRAY_TRACE статистика может терять или объединять разные машины; миграция важна, функциональная тяжесть ниже основного протокола. Blame 8ad48d9508 (2026-12-21).

- **Level_Bullet_Manager.h:88–90, .cpp:43–62,1813.** Внутриигровой фильтр повторного события хранит ID автомобиля в u16 и использует старый sentinel; идентичности с одинаковыми младшими битами перестают различаться. SelfTest/LevelSelfTests.cpp:1848–1852 проверяет только ID 1,2,3. В будущей проверке использовать также ID за старой границей, не изменять игровую механику.

- **xrEngine/Render.h:388–391; Layers/xrRenderPC_R4/r4.h:204–208; r4_R_render.cpp:366–377; ImUtils/Viewer/ViewerSession.cpp:303,1070,1792–1802,1823; ViewerWindow.cpp:1356–1362.** WireframeObjectId проходит через u16 и имеет -1/-2/-3 как специальных селекторов (65535/65534/65533). Теперь эти три значения могут быть настоящими ID; остальные выше 65535 обрезаются. UI хранит int, поэтому и signed domain нужно проверить. Не смешивать объектный ID и режим отображения, даже при расширении поля. Commit de117758c3.

#### P0 — условный legacy путь Упаковка action_object_id()

```cpp
return ((id0 << 16) | id1);  // uid()
return u16(action_id >> 16);  // action_object_id()
return (action_id & 0xffff);  // action_state_id()
```

Legacy/object_handler_planner.h:55–62, _inline.h:17–30, _impl.h:11–33, .cpp:60,108,117–119,168–170,225,236,301. u32 ключ физически хранит лишь 16 бит объектного ID. Одни и те же младшие 16 бит разных объектов дают один ключ. Обычная замена типа результата ничего не исправляет. USE_OLD_OBJECT_PLANNER = 0 (src/xrGame/StdAfx.h:52); ветвь legacy условная, поэтому отдельно решить поддерживать или удалить её после согласования. Если поддерживать, нужен единый безопасный составной ключ и сквозная совместимость планировщика. Сравнение из старого пути также использует sentinel 0xffff, не взаимозаменяемый с нынешним INVALID_OBJECT_ID.

#### Проверка struct/union и форматов — не ложные срабатывания Битовая упаковка

- xrServer.h:148–180 IDChunkSetLow::USet хранит не ID, а по одному биту занятости на 8 ID; сам ID вычисляется по индексам чанка. Поля очереди и set используют ALife::_OBJECT_ID. Нельзя расширять u8 занятости до u32 лишь из-за названия. Чтение/запись разных членов union/битовые поля зависят от принятых ABI/компиляторов, это отдельный вопрос переносимости, не миграция ширины ID.

- xr_object.h:103–123 net_ID уже ALife::_OBJECT_ID вне union; union хранит 32-битные флаги объекта. NET_Queue.h:11–14, Level.h:319–325 имеют u16 ID как номер сообщения, а destination/dest/SpawnID имеют правильный объектный тип. xrServer.cpp:279,2725,2773,2787 и alife_simulator_base.cpp:237/297 — заголовки сообщений, не ID объектов.

- game_base.h:111 PLAYER_ITEMS_LIST = xr_vector<u16> — код упаковки двух байт индекса шаблона/дополнений (game_sv_deathmatch.cpp:941,968–972), не объектные ID. Не расширять протокол механически.

- XRServer_Object_Base.cpp:215–217,233–235 пишет младшую и старшую половины ID и родителя/фантома; позднее читает все половины. Это намеренный versioned формат, не потеря старших битов. При старом формате SpawnWrite::ObjectID проверяет представимость.

- xr_object_list.cpp:27 начальное resize до 65536 — не предел, net_Register:326–328 автоматически расширяет; рассмотреть расход памяти при больших разреженных ID отдельно, не считать начальную ёмкость ошибкой.

- AST-скан union и полей с шириной :16 в xrCore/xrEngine/xrGame/xrPhysics/xrServerEntities/Layers выявил две ID-подобные union в SkeletonX.h (индексы костей/cache, не игровые object ID), ни одного распознанного 16-битного поля с именем объектного ID. Это скан определённых шаблонов, не доказательство отсутствия скрытых макроупаковок. Скрипты Lua исключены по просьбе пользователя.


<a id="squadloops"></a>


## P1/P2 — Seniority hierarchy, squad lookup, повторные обходы и spectator

Уточнение после аудита циклов: не считать число for признаком ошибки. Проверяем побочные эффекты, сложность, общий/частный источник, периодичность и контракт на существование объекта. Исходники не изменять. Статический аудит, не профилирование.

### P1/P2 — чтение создаёт тысячи групп

`src/xrGame/Spectator.cpp:64,130–165`: CSpectator::UpdateCL в fallback-ветке после обычного MP-пути обходит T.squads() → S.groups() → G.members() ради актёра с look_idx. `team_hierarchy_holder.h:18` — 256 слотов, `squad_hierarchy_holder.h:23` — 32 группы; конструкторы заполняют нулями. Однако `team_hierarchy_holder.cpp:20–25` и `squad_hierarchy_holder.cpp:21–26` создают отсутствующую запись при обращении даже через const. При полном проходе до 256 squad и 8192 group объектов на команду, в том числе пустых; затем проход повторяется при попадании в этот fallback, но не создаёт их заново. Это старый код, есть в базе 2022; не все режимы попадают в ветку. Перебирать уже имеющиеся указатели, пропускать null; если нужен именно игрок, существующий Game().players + net_Find используется в SelectNextPlayerToLook (:534–595), но фильтры команды/живых/порядок и SP отличаются. Выбор цели при смене/исчезновении, не каждый кадр. Сохранять правила режима.

### P1 — get_squad: границы и nullable-слоты

`ai/monsters/ai_monster_squad_manager.cpp:82–90`: VERIFY проверяет только три размера, отсутствует тест значения конечного указателя, resize создаёт пустые промежуточные слоты (register_member :24–74). В обычной Release VERIFY исчезает, invalid indexes дают UB. В `xrCore/xrDebug_macros.h:20–25,109,172–175` R_ASSERT также исчезает при SHIPPING_BUILD; даже R_ASSERT в обычной сборке может быть проигнорирован. Если отсутствие допустимо, единый nullable lookup с проверкой всех границ и вызывающий код обрабатывает nullptr; обязательное членство — явно проверяемый контракт на регистрации/смене группы/teardown и fail-fast либо пропуск операции при нарушении, не насыпать проверки во все методы. `get_squad(const CEntity*)` тоже предполагает non-null entity. 24 прямых выражения get_squad(...)->... (некоторые защищены внешним if), плюс сохранённые указатели. Примеры: remove_member :79; CBaseMonster::squad_notify (base_monster_think.cpp:527–553) без проверки; monster_cover_manager.cpp:120–121; dog_state_manager.cpp:57,97,103 повторно получает squad, затем разыменовывает; rats/ai_rat.cpp:437–439 повторяет lookup до трёх раз. group_states/group_state_attack_inline.h:55–67 уже имеет проверенный squad и повторно ищет его — использовать локальный указатель, если SetLeader не меняет членство. bloodsucker_state_manager.cpp:55–59 уже проверяет. Это риски при нарушении жизненного цикла, падение при нормальном сценарии не воспроизводилось.

`squad_hierarchy_holder.h:23` max_group_count=32, `squad_hierarchy_holder.cpp:23–25` только VERIFY3 перед индексированием; team/squad по 256, сетевые g_Group сериализуются u8 (Creature.cpp:226), значит нужно отдельно подтвердить диапазон 0..31 для этой иерархии. Не подменять валидный ID clamp-ом. `group_hierarchy_holder.cpp:120–128` проверяет leader() группы, но разыменовывает squad().leader() без проверки — проверить инвариант и ветки смены лидера.

### P2 — два уровня registry и полный обход при удалениях

`ai_monster_squad_manager.h:9–24` отдельная трёхуровневая структура Monster Team/Level/Squad с теми же ID, при этом CGroupHierarchyHolder хранит свои members и общие senses. Разные payload (goals/commands vs senses/agent), не удалять вслепую; возможно единый ключ/реестр и отдельные данные. `ai_monster_squad_manager.cpp:13–22` destructor и :131–147 teardown — полный обход оправдан, не hot path. :103–129 remove_links вызывается из `base_monster.cpp:882` при net_Relcase, уже дедуплицирует один объект на кадр, затем обход всех групп и в `ai_monster_squad.cpp:170–189` два прохода по goals/commands, даже если объект нигде не упомянут. Для массового удаления много повторных полных обходов; сначала профиль, затем активный список групп или индекс зависимостей при реальной нагрузке. Нельзя чистить только собственную группу: ссылка на удаляемый объект может быть в другой. :24–74 register_member дублирует resize/create в четырёх ветках и вручную заполняет новые ячейки nullptr, хотя resize стандартного vector value-initializes указатели; проверить allocator/инварианты.

### P2 — одна общая память, повторный проход на каждого NPC

`group_hierarchy_holder.cpp:99–106` связывает всех CCreature группы с одними visible/sound/hit vectors. `memory_manager.cpp:126–160` при каждом обновлении члена три update и три перебора объектов. `visual_memory_manager.cpp:713–792`, sound_memory_manager.cpp:318–332, hit_memory_manager.cpp:194–208 удаляют offline entries через erase/remove_if по общим векторам. Проверить целесообразность очистки один раз на группу/по событию изменения, а не N раз при N членах. Персональные маски видимости, времена, опасности и наблюдения оставить индивидуальными; переносить лишь общую проверку уничтожения/родителя с корректной синхронизацией. `agent_memory_manager.cpp:56–69` отдельный проход visibles для m_visible при удалении mask можно объединить с обработкой m_squad_mask в том же проходе. `hit_memory_manager.cpp:215–221` на каждый новый максимум удаляет/создаёт selected hit; `sound_memory_manager.cpp:334–346` при каждом новом минимуме выделяет новый CSoundObject, теряя предыдущий pointer; обе ветки DEBUG-only (соответствующие .h:13–15). Выбрать победителя, копировать один раз, проверить владение. В sound это потенциально подтверждаемая утечка для нескольких улучшений минимума в одном update, не измерена.

### P2 — периодическая обработка ActorAura

`Actor.cpp:2972–2977` каждый CActor::shedule_Update вызывает общий Level().AuraEffects().update(*this). `CActorAuraPostEffectsBalancer.cpp:197–221` для 5 типов обход всей m_records, выделение candidates, сортировка всех кандидатов, оставляет лишь два. :230–277 строит временные map/vector и снова перебирает m_running для каждого типа. Один проход с top-2 каждого типа (тот же comparator/tie handling), не сортировать всё, избавляться от аллокаций только после подтверждения. Отдельно проверить какой CActor должен обновлять глобальный визуальный эффект и жизненный цикл m_actor. Не уменьшать частоту без теста визуального состояния.

### P2 — повторное чтение visual memory

`WeaponBinocularsVision.cpp:204–245` цикл уже идёт по visual memory, но вызов visible_right_now на каждой записи заново делает std::find по тому же вектору (visual_memory_manager.cpp:196–231); затем find_if по m_active_objects. O(V²+V*A) для успешных совпадений в худшем случае. Важно сохранить исключения should_ignore_object, маску, timestamp, альтернативу holder (машины); использовать текущую запись только при эквивалентности, индекс при измеримой необходимости. `:246–250` std::sort вектора SBinocVisibleObj* сортирует указатели, а не оператор сравнения объектов в WeaponBinocularsVision.h:28, поэтому удаление только invalid tail может оставить invalid между valid — P1 условный UI дефект. Проверить с перемешанными адресами, linear erase/remove для удалённых, порядок отрисовки сохранить.

### P2/P3 — CSE_Temporary: отдельный класс или свойство серверного объекта

`xrServerEntities/xrServer_Objects.h:306–310`: прямой наследник CSE_Abstract, только u32 m_tNodeID; `xrServer_Objects.cpp:150–189` конструктор u32(-1), STATE_Read/Write один u32, новые STATE/UPDATE chunks, пустой UPDATE. Тип уже присутствовал в базе 2022. `object_factory_register.cpp:385–386` два игровых класса зарегистрированы на CSE_Temporary; `xrServer_Objects_script.cpp:168–176` публичное имя cse_temporary. `GameObject.cpp:435–447` spawn находит node ID сперва через cast_alife_object, потом через smart_cast<CSE_Temporary*>; CSE_ALifeObject также имеет m_tNodeID (xrServer_Objects_ALife.h:127). Это дублированное представление расположения. Определить единый интерфейс чтения/установки level vertex (или общий член базового объекта с совместимой сериализацией), не добавлять весь ALifeDynamicObject для временной сущности. Не переносить node ID в общий сетевой пакет вслепую, проверить версию spawn, старые сейвы, Lua binding и factory. У CSE_Abstract уже есть m_bALifeControl (:108), но флаг сам по себе не гарантирует временность или возможность сохранения. flCanSave/can_save определены на CSE_ALifeObject, не на абстрактной базе. Прежде чем объединять типы, отделить явный контракт «сохраняемый / временный» от «участвует в ALife» и от наличия уровня/узла. Обычный spectator не обязан быть ALifeObject.

### P2 — CollectChildrenTree: история и дублирование восстановления

`7e3e51fc41ba992a4ae56fc813b0b7b32080bd50`, author v2v3v4, author date 07.11.2026, committer Drombeys 24.11.2026 (заголовок коммита: «нейрододеп по аттатчам»). До него remove_online сохранял только `m_saved_chidren = object->children`; сам Perform_destroy рекурсивно отсоединяет и уничтожает серверных детей. Из diff видно, что новый механизм пытается сохранить вложенные связи: добавляет hash map ID → OBJECT_VECTOR, рекурсивный сбор, SavedChildren, и одинаковый fallback в три add_offline. Это не доказательство того, что вложенная поддержка не нужна. `de117758c3307b432c94fdcc4ee03207c350a37a` (wh1t3lord 27.11.2026, большой parallel viewer change) заменил копирование на заполнение filtered children. `c3fd96d0dc` 29.11 — диагностика отсутствующих детей и exception can_save. `ba4ed5c31192c1b7344515000816f2374a182c5d` 13.12 — временные объекты (Aphile). В описании последней правки прямо указано воспроизведение в IWP с al_switch_distance 5, но после правки runtime verification не проводилось.
Совпадающие ветки: `alife_dynamic_object.cpp:148–155`, `alife_monster_base.cpp:138–145`, `alife_trader_abstract.cpp:204–211`. В каждой: если live children не пусты — вызвать child->add_offline(child->children); иначе вторичный lookup SavedChildren(child->ID). Вокруг тоже почти один flow: найти ребёнка, снять online, привести к InventoryItem, рекурсия, PerformIDgen, can_save/release, регистрация графа и parent. Отличия (логирование, missing child, clear_client_data vs clear(), attach и brain callbacks) сохранить и проверить. Сначала выделить общий алгоритм восстановления дочерних связей в уже существующем ALife-классе, а не третью сущность-реестр или три одинаковых helpers; проверить необходимость snapshot на каждом узле и возможность хранить единственный источник ALife hierarchy при сетевом destroy. Не удалять текущую поддержку вложенности без тестов: NPC, inventory owner, вложенные объекты 2+ уровней, временные и несохраняемые, повторное online/offline, client data, ID/parent, save/load и multiplayer.

### P1 — XRServer Perform_destroy может зациклиться на отсутствующем ребёнке

`xrGame/xrServer.cpp:1939–1953`: while (!object->children.empty()) получает последний id через get_entity_from_eid. При I_ASSERT_M(child, ...) == false тело не отсоединяет, не удаляет id, не завершает цикл. При игнорировании assert в debug либо shipping (I_ASSERT_M просто проверяет bool) состояние неизменно и цикл повторяется бесконечно. Это тот же класс ошибки рассогласованного дерева, при котором CollectChildrenTree выявляет отсутствующего ребёнка. Предпочтительно проверять целостность до начала destructive transition; если сломана, диагностировать и выбрать корректный путь завершения/восстановления, а не продолжать итерацию без прогресса. Runtime воспроизведение не делалось.

### P2 — children и ID_Parent: исходный контракт сериализации и online/offline

Подтверждение по базе 2022 (75086d14067c2a4c2466d56c8c4755e426a5694f) и текущему develop. `xrServerEntities/xrServer_Object_Base.cpp:195–275,297–405` Spawn_Write/Read пишут ID, ID_Parent, ID_Phantom, затем STATE. В старой базе также записывались parent ID, а отдельного вектора children не было даже тогда. Новый Spawn_Serialize :540–544 сохраняет те же три ID. В C++ серверных сущностях вектор `children` не сериализуется непосредственно через STATE/UPDATE; CALifeObjectRegistry::save/Serialize :49–82,105–116,128–145 обходит корни и рекурсивно записывает дочерние CSE отдельно в порядке parent → child. После загрузки `alife_storage_manager.cpp:231–245` повторно регистрирует загруженные объекты, `alife_simulator_base2.cpp:38–50` по ID_Parent добавляет item ID в parent.children и вызывает attach без повторного добавления. При обычном серверном спауне `xrServer.cpp:3777–3788` parent.children.push_back(E->ID); на клиенте `Level_network_spawn.cpp:342–359` из ID_Parent создаётся GE_OWNERSHIP_TAKE (активная ветка уже Реальная причина необходимости снапшота при текущем offline: `xrServer.cpp:1939–1953` Perform_destroy проходит children, вызывает Perform_reject :2874–2890 → Process_event_reject :3630–3637 (очищает ID_Parent и удаляет обратную связь), затем рекурсивно уничтожает сетевые сущности. Та же причина не касается обычного connect spawn, где parent сохраняется. Для упрощения отделить ALife ownership от server/client teardown, оставить одну каноническую связь ID_Parent и согласованное кешированное children, не добавлять ещё один формат записи. Если серверный teardown обязан сбросить обе связи, сохранить только необходимый контекст в одной операции и восстановить посредством общего attach. Тестировать вложенность, parent-first, offline/online, storage load, spawn reconnect. Нужна сверка связей на каждом переходе.

### P2 — Perform_connect_spawn: parent-first и квадратичный поиск

Текущий `xrServer.cpp:2118–2198`, прежний `xrServer_CL_connect.cpp:9–66` в базе 2022. Перед отправкой дочернего объекта рекурсивно вызывает Perform_connect_spawn для ID_Parent (:2139–2143), так что владелец/контейнер отправляется раньше вложенного объекта при корректной ациклической иерархии. `SendConnectionData:2207–2221` очищает conn_spawned_ids, сбрасывает net_Processed у всех и запускает обход всех entities. В :2121–2127 std::find по growing xr_vector conn_spawned_ids + push_back перед рекурсией; при N объектах O(N²) сравнений даже без родителей (для 50k около 1,25 млрд в худшем сценарии). net_Processed одновременно уже хранит факт отправки, но выставляется в конце, а conn_spawned_ids до recursion защищает от повторного захода. Не удалять guard просто так; один per-connection state на ID (не посещён / visiting / отправлен / пропущен), без линейного поиска и двойного источника. При цикле или отсутствующем/phantom parent сейчас защита лишь прекращает повторную рекурсию, не гарантирует корректный порядок/валидность связи; добавить диагностику и сохранить фильтры. Код старый, не считать AI. Не менять порядок или протокол до проверки подключения большой локации.

### P2 — connection: IX-Ray / FreeMP / remote SP против clean_sync

Сравнение локальной ветки `origin/clean_sync` в AnomalyTogetherAOE, commit 4473278d820c6185f62e5a88d16ccce4499e3f55 (не проверенный remote AT-Monolith). **clean_sync:** `src/xrGame/xrServer_Connect.cpp:231–250` очищает per-client conn_spawned_ids, отправляет game state, вызывает game->OnPlayerConnect до net_Export; `game_sv_single.cpp:127–138` finds stored player или SpawnPlayer(mp_actor). Затем net_Export (:21–111) строит батчи M_SV_SPAWNS, для удалённого клиента проходит entities и полный ALife object registry (:103–109), host получает только live entities. Parent устанавливается первым через server.ID_to_entity или fallback ALife (:38–44), после записи проходит children (:94–100); per-client xr_set<ALife::_OBJECT_ID> и insert.second вместо growing vector/std::find (:35, xrServer.h:32). Remote dynamic CSE flag M_SPAWN_OFFLINE для offline/group (:68–80), отдельно отправляемый свой actor не дублируется; chunks с длиной u32, batch flush/сжатие. `Level_network_messages.cpp:87–112` разбор батча, `Level_network_spawn.cpp:34–86` Spawn_Read + UPDATE_Read + SPECIAL_Read, remote регистрирует dynamic CSE в ALife :67–70; offline не создаёт CObject. Это реплика серверного ALife, а не только видимых объектов.
**IX-Ray:** `xrServer.cpp:2227–2258` Export_game_type/Perform_game_export, SendConnectionData до OnPlayerConnect; :2207–2221 только entities, :2118–2198 по одному Spawn_Write + UPDATE_Write и FreeMP SyncWrite. Полного M_SV_SPAWNS/M_SPAWN_OFFLINE протокола и обхода ALife registry при connect в проверенных исходниках не найдено. `game_sv_mp.cpp:534–548` создаёт ALife simulator на сервере при наличии alife.spawn, а `FreeMP/game_sv_freemp.cpp:146–185,249–285` сначала появляется spectator при ConnectFinished, по Ready затем RespawnPlayer. `game_sv_single.cpp:41–117` добавлен другой remote-SP путь: клиенту после SendConnectionData сервер создаёт actor через spawn_item_online, если нужно ждёт reference actor. `Level_network_spawn.cpp:136–175` принимает отдельный Spawn, materializes CObject, удаляет временный CSE; нет клиентской регистрации полного ALife. В режиме linked viewer используются контексты и SmartZone proxy (`alife_simulator_script.cpp:40–60,95–106`, `Level_network_spawn.cpp:384–396`); это не доказательство сетевой репликации CSE для внешнего клиента. GE_SYNC_ALIFEITEM (:3295–3302) обновляет condition предмета на сервере, не целый ALife. Сборка или совместное подключение не тестировались.
Рекомендуемая задача: решить, требуется ли полная offline ALife-зеркалка, или достаточно серверной симуляции + нужных запросов. Если нужна совместимость с COOP логикой, взять архитектурные принципы clean_sync (per-client visited, parent-first, отдельное состояние offline CSE, батчирование, подключение actor до общего экспорта с явной дедупликацией), не копировать целиком: snapshot полного мира имеет цену памяти/сети, требуется лимит и порядок регистрации, контроль cycles/oversized records, независимые форматы и права на изменения. Существующий clean_sync использует xr_set (логарифмический поиск), не гарантирует полностью линейный export и не является автоматически совместимым с IX-Ray save/version/SyncWrite, FreeMP и viewer. Не делать вторую реализацию поверх старой, сначала выбрать контракт подключения.

### P1 — CollectChildrenTree продолжает работу после ASSERT

`xrGame/alife_switch_manager.cpp:76–102`: для child отсутствующего в ALife registry проверяется наличие server entity. Коммит ba4ed5c311 (13.12.2026) добавил исключение для CSE_Temporary (:88–91), потому что временные объекты легально могут быть дочерними server entity без ALife-регистрации. Есть отдельная ветка DynamicChild && !can_save. Но если не сработала ни одна, :98 R_ASSERT3(false), затем :100 добавляет ChildID и :101 CollectChildrenTree(child) уже с nullptr! В SHIPPING_BUILD R_ASSERT3 пуст; в иных сборках при игнорировании assert также будет null deref :78. Не просто заменить все пропущенные объекты на continue: различать подтверждённые временные/несохраняемые и действительно сломанные связи; прервать/откатить переключение offline либо явная безопасная политика ошибки, не оставлять частично собранное дерево. `:28–44,120–128` дополнительно повторный фильтр remove_non_savable_predicate использует get_entity_from_eid, два DEBUG-only VERIFY и разыменование; проверьте почему проверка can_save отдельно только для inventory owner, отличия прямого и nested child, избежать расходящихся правил. Не исправлять до согласования. Сетевой и runtime тест offline switch/старых объектов ещё не выполнен.

### P2/P3 — spectator camera отдельно от entity

`Level_network_Demo.cpp:243–263` SpawnDemoSpectator создаёт fake CSE_Spectator с LOCAL|ASPLAYER|PHANTOM, назначает RP, спавнит. `FDemoRecord.h:11–15` уже есть CEffectorCam + IInputReceiver, console_commands.cpp:513 добавляет CDemoRecord через Cameras().AddCamEffector. Для локального демо/свободной камеры разумнее использовать существующий контроллер камеры (без записи/редакторских побочных эффектов), не новый CSE_Temporary. Но сетевой spectator сейчас является xrClientData::owner, используется game_sv_mp.cpp:597–625 RespawnPlayer (и переход spectator↔actor), game_sv_base.cpp:493–522 assign_RP, Spectator.cpp:488–523 spawn/camera restrictions, :527–531 map notify. Режимы наблюдения, GameID, respawn, фильтры команд, владение и синхронизация UI должны сохраниться. Сначала отделить чистую локальную камеру, затем, если есть смысл, хранить spectator state в game_PlayerState/session вместо сущности и мигрировать протокол/сохранения/клиентские вызовы. Нельзя просто заменить сетевой spectator полной demo_record: есть editor grab/input/pause/screenshot и права доступа.

### 24 прямых места использования — ручная проверка контракта

```cpp
src/xrGame/ai/monsters/ai_monster_squad_manager.cpp:79:	get_squad(team_id, squad_id, group_id)->RemoveMember(e);
src/xrGame/ai/monsters/basemonster/base_monster.cpp:649:			u8 objects_count = monster_squad().get_squad(this)->get_count(this, 20.f);
src/xrGame/ai/monsters/bloodsucker/bloodsucker_attack_state_hide_inline.h:63:		monster_squad().get_squad(object)->unlock_cover(m_target_node);
src/xrGame/ai/monsters/bloodsucker/bloodsucker_attack_state_hide_inline.h:72:		monster_squad().get_squad(object)->unlock_cover(m_target_node);
src/xrGame/ai/monsters/bloodsucker/bloodsucker_attack_state_hide_inline.h:123:		monster_squad().get_squad(object)->unlock_cover(m_target_node);
src/xrGame/ai/monsters/bloodsucker/bloodsucker_attack_state_hide_inline.h:144:	monster_squad().get_squad(object)->lock_cover(m_target_node);
src/xrGame/ai/monsters/bloodsucker/bloodsucker_predator_lite_inline.h:85:		monster_squad().get_squad(object)->unlock_cover(m_target_node);
src/xrGame/ai/monsters/bloodsucker/bloodsucker_predator_lite_inline.h:96:		monster_squad().get_squad(object)->unlock_cover(m_target_node);
src/xrGame/ai/monsters/bloodsucker/bloodsucker_predator_lite_inline.h:200:		monster_squad().get_squad(object)->unlock_cover(m_target_node);
src/xrGame/ai/monsters/bloodsucker/bloodsucker_predator_lite_inline.h:220:	monster_squad().get_squad(object)->lock_cover(m_target_node);
src/xrGame/ai/monsters/group_states/group_state_attack_inline.h:67:			monster_squad().get_squad(this->object)->set_squad_index(this->object->EnemyMan.get_enemy());
src/xrGame/ai/monsters/rats/ai_rat.cpp:437:	if (!monster_squad().get_squad(this)->GetLeader() || !monster_squad().get_squad(this)->GetLeader()->g_Alive())
src/xrGame/ai/monsters/rats/ai_rat.cpp:439:		monster_squad().get_squad(this)->SetLeader(this);
src/xrGame/ai/monsters/rats/ai_rat.cpp:449:	if (monster_squad().get_squad(this)->GetLeader() == this) {
src/xrGame/ai/monsters/rats/ai_rat_templates.cpp:508:		monster_squad().get_squad(this)->SetLeader(this);
src/xrGame/ai/monsters/states/monster_state_eat_inline.h:54:	monster_squad().get_squad(this->object)->lock_corpse(this->object->CorpseMan.get_corpse());
src/xrGame/ai/monsters/states/monster_state_eat_inline.h:63:	if (corpse) monster_squad().get_squad(this->object)->unlock_corpse(corpse);
src/xrGame/ai/monsters/states/monster_state_eat_inline.h:72:	if (corpse) monster_squad().get_squad(this->object)->unlock_corpse(corpse);
src/xrGame/ai/monsters/states/monster_state_eat_inline.h:252:		!monster_squad().get_squad(this->object)->is_locked_corpse(this->object->CorpseMan.get_corpse())
src/xrGame/ai/monsters/states/monster_state_rest_inline.h:109:				if (monster_squad().get_squad(this->object)->GetCommand(this->object).type == SC_REST) {
src/xrGame/ai/monsters/states/monster_state_rest_inline.h:112:				} else if (monster_squad().get_squad(this->object)->GetCommand(this->object).type == SC_FOLLOW) {
src/xrGame/ai/monsters/states/monster_state_squad_rest_follow_inline.h:35:	SSquadCommand &command = monster_squad().get_squad(this->object)->GetCommand(this->object);
src/xrGame/ai/monsters/states/monster_state_squad_rest_follow_inline.h:42:	SSquadCommand &command = monster_squad().get_squad(this->object)->GetCommand(this->object);
src/xrGame/ai/monsters/states/monster_state_squad_rest_follow_inline.h:75:		Fvector dest_pos = monster_squad().get_squad(this->object)->GetCommand(this->object).position;
```


<a id="memoryaudit"></a>


## Память, владение и жизненный цикл

Аудит без изменения исходников. Raw pointer не обязательно владеет объектом. Базовые объекты, реестры, intrusive callback и lifetime между модулями требуют отдельного анализа. Статические дефекты ниже не воспроизводились в игре.

### P1 — подтверждённые дефекты и непредусмотренный рост памяти

**XR_IOConsole.cpp:648–737** ExecuteCommand: три массива new char[str_size+1] (651–653), после remove_spaces ранний return при edt[0]==0 (666–669) пропускает все три xr_delete внизу. Пустая/пробельная команда протекает, если достигнет этой функции. До изменения 0d888e4d0a (2023-11-05) использовался стек; ранний выход остался. Обычная ветка также использует scalar xr_delete для массивов char; при текущем allocator тривиальные элементы могут освободиться корректно, но пара API непоследовательна. RAII-буфер/строка с сохранением NUL, поведения split_cmd и истории команд.

**xrCore/memory/xrMemory.cpp:99–104** wchar_t* xr_strdup: len — количество wchar_t с NUL, выделяет new wchar_t[len], но CopyMemory(memory,string,len) есть memcpy в байтах (xrMemory_pso.h:11). Копируется только часть wide string, NUL может отсутствовать. f4a154096e (2026-10-21). Вызов этой перегрузки в проверенном срезе не подтверждён; сама реализация неверна. Согласовать allocator и копировать len*sizeof(wchar_t).

**xrCore/net_utils.h:69–73, NET_utils.cpp:20–76,88–123** NET_Packet_byte_vector_pool: CalculateSize = (DesiredSize / 16384 + (DesiredSize != 16384))*16384. Для точных кратных больше 16 КБ всегда лишний блок: 32768 → 49152 → 65536 при последовательном копировании, поскольку copy constructor/assignment передают other.BuffSize вместо UsedSize. Копируется вся ёмкость, а не фактические данные. Пул сохраняет освобождённые буферы по размерам до статического деструктора, верхний лимит не виден. Не баг каждой посылки, но конкретное раздувание ёмкости и удержание памяти. new BYTE[] на :51, xr_delete(buff) на :27 — согласовать массивный/сырой allocator; отдельно проверить self-move (:132–144 теряет собственные данные при self-assignment). Коммит округления d1598a8da0 (2026-03-31). Приоритет проверить копии/рост и реальные объёмы буферов, не уничтожать пул вслепую.

**xrMemory.h:65–74** throwing operator new/new[] напрямую возвращает результат Memory.mem_alloc. CMemAllocMimalloc::alloc и CMemAllocPure::alloc возвращают результат mi_malloc/malloc без проверки. При OOM возможен nullptr вместо std::bad_alloc/оговорённого fail-fast. Отдельно: xr_delete(T* const&) в xrMemory_subst_msvc.h:63–71 изменяет исходный указатель через const_cast, что является UB для действительно const-объекта. Проверить вызовы и контракты; не заменять на произвольный new/delete между allocator/DLL.

**DenseHashMap.h:751,830,839,984** сырой malloc/realloc без проверки; realloc присваивается непосредственно table, при ошибке утрата старого адреса и заполнение по nullptr. Однако единственный найденный include — src/test/benchmark/TestContainersAssociative.cpp:7, не активный hotpath движка; P3 до подтверждения использования. TraceRecorder.cpp использует std::malloc/realloc/free с проверками; вероятно намеренно, Memory.mem_alloc сам пишет PROF_MEM_ALLOC_CAPTURE, поэтому перевод его внутренних буферов на трассируемый allocator способен вызвать рекурсию.

### P1/P2 — подписка и время жизни

**inventory_item.cpp:440–454,79–104,1170–1185**: в DEBUG при bDebug+dbg_draw_invitem каждый UpdateCL удаляет и добавляет this в Device.seqRender. CRegistrator (xrEngine/pure.h:46–150) держит raw pointer, Add без проверки дубликата, Remove и Add вне Process вызывают Resort с сортировкой/очисткой. Ни destructor, ни net_Destroy CInventoryItem не отписывают этот callback; OnRender в DEBUG_DRAW :1712–1727. Даже bDebug=false не снимает ранее добавленный обработчик. Общая очистка списка в Device_destroy.cpp:67 только при уничтожении Device. Условный риск висячего указателя при уничтожении предмета с активной отрисовкой; runtime не воспроизведён. Проверить регистрацию/отписку по переходу флага и сетевому уничтожению, не на каждом кадре.

**eatable_item.cpp:176,225–** delayed SetLeftCallback захватывает this (CEatableItem), HudAnimatorManager.cpp:95–100 вызывает сохранённый delegate позже. StopAnimator :47–58 очищает, но отдельной отмены этого callback в CEatableItem при detach/net_Destroy не найдено; CActor::net_Relcase (Actor_Network.cpp:847–876) не отменяет его явно. EatableEffects выбирает CurrentControlEntity вместо исходного пользователя. Возможна отмена из другой цепочки, поэтому проверить уничтожение/перенос предмета до animation mark, смену локального игрока. Не утверждать UAF без воспроизведения.

**Inventory.cpp:1117 / CustomDevice.cpp:142–148,299–307,889–900**: lambda захватывает CInventory* this, устройство хранит std::function до eHidden/idle. OnH_B_Independent вызывает SwitchState(eHidden), на клиенте callback может сработать во время отсоединения. Проверить смерть владельца, переход уровня, передачу детектора, повторную смену активного предмета. Анимационный callback нужен, но срок жизни обеих сторон должен быть согласован.

**actor_input_handler.h:5–17 / .cpp:6–37**: старый GSC-класс, в снимке 2022 идентичен. m_actor не инициализирован в объявлении, reinit обнуляет только своё поле, install() и install(CActor*) повторяют привязку, release без проверки соответствия текущему handler сбрасывает ссылку актёра. CControlledActor (контролёр/кровосос) реально наследует этот интерфейс. Проверить reinit/перепривязку/net_Relcase и уничтожение обеих сторон; отсутствие virtual destructor не ошибка, пока нет polymorphic delete через base. Не удалять класс по форме.

**Контрпримеры**: Actor.cpp:274,281 удаляет регистрацию из Device.seqFrame/seqRender в destructor; Helicopter.cpp:254 снимает seqRender в net_Destroy; IPowerManager.cpp:18, PowerBank.cpp:20, CinemaPlayer.cpp:158 снимают callback. Не объявлять все raw pointers утечками. CHolderCustom уже проверен в предыдущей вкладке.

### P1/P2 — alloca / malloca

89 лексических _alloca/alloca в выбранных модулях, три AST-вызова непосредственно внутри циклов. _malloca/_freea в своём коде не найдено; отдельно сторонний ImGuizmo.cpp:40–41,2748,2848. В отличие от _malloca, alloca не требует free, память живёт до возврата из функции (не до завершения итерации). Проверять верхнюю границу и переполнение размеров; фиксированные малые буферы не проблема.
**game_cl_capture_the_artefact.cpp:1192–1201,1259,1272**: размер из P.B.data.size()+1, три первичных буфера, MAX_VOTE_PARAMS буферов в цикле и ещё две составные строки; динамический стек многократно превосходит размер пакета. :1249 аллокация в цикле с break, выполняется максимум один раз. Проверить предел пакета, B.data и размер после локализации, не переносить каждый буфер в heap без анализа.
**stalker_movement_manager_smart_cover_loopholes.cpp:389**: временный buffer_vector<shared_str> в цикле обхода exitable loopholes; размер зависит от m_temp_loophole_path.size(); стек накапливается на всех итерациях до конца функции. Перепроверить реальные пределы маршрута, можно переиспользовать временный контейнер. **GametaskManager.cpp:301**: снимок списка задач для UpdateTasks; необходима независимость от изменения контейнера, но размер стека динамический. **Level_network_map_sync.cpp:11** фиксированный блок 128 KiB на стеке; кандидат на контролируемый буфер, не доказан сбой. **filetransfer_node.cpp:25,67** allocation до проверки размера относительно NET_PacketSizeLimit; сначала валидировать размер и остаток. **log.cpp:48,57** buffer_size зависит от длины строки; проверить реальную верхнюю границу.

### xr_new и raw CRT

В срезе core/game/engine/physics/server/net/sound/RHI/UI только два активных текстовых вызова xr_new, WeaponMounted.cpp:44,363, но этот файл исключён XGM_SRC_FILES в xrGame/CMakeLists.txt:193. Остальное — комментарии. Глобальные new/delete уже заменены в xrMemory.h:65–74 на Memory.mem_alloc/mem_free, mimalloc обычно включён, ASAN использует другой backend. Не пытаться возвращать xr_new во весь проект ради стиля. Raw malloc/free в сторонних API и профайлере могут быть правильной парой.

**1041** xr_delete
**139** xr_free
**88** _alloca
**26** xr_alloc
**26** xr_malloc
**23** free
**11** realloc
**9** malloc
**8** xr_realloc
**2** calloc
**2** xr_new
**1** alloca

AST: 2723 new_expression, 98 delete_expression; 1781 files with partial parse. Counts not allocation/deallocation balance; xr_delete, RAII, ownership transfer, pools and external APIs differ. Lexical scan excludes third-party and Doug Lea allocator; macro names, declarations and partial parser results may occur. 899 class records include destructors. Narrow net_Spawn member-allocation scan found no missing mention in corresponding net_Destroy/destructor; this is not proof of absence of leaks.

### Stack and allocation API inventory

*Полная таблица (196 строк) находится в HTML-аудите; вручную разобранные примеры сохранены выше.*


<a id="rendernetwork"></a>


### P2, отдельная задача совместимости: реальные DX9/DX10 fallback

Оригинальный STALKER работал на старых DX9/DX10 GPU; сохранение совместимости с таким железом — требование пользователя, не гарантированный результат современного R4. Низкие настройки R4 не заменяют другой API/feature level. В текущем develop клиентский InitializeNotDedicated загружает только xrRender_R4 (EngineAPI.cpp:101–113), renderer_r1/r2 — alias режима освещения (53–68), не backend. Dedicated xrRender_DS0 — серверный render stub, не игровой fallback. ERHI_API_LAYER только D3D11 (xrRHI/RHIEnums.h:5–9). Общий CreateD3D11 просит FL11_1,11_0,10_1 (Device.cpp:298–312), путь AMD также 10_0 (AMDGPUTransferee.cpp:320–370); возможность запуска и корректного рендера на FL10.x не доказана, FL9.x вообще не запрашивается.

**Точная точка восстановления:** commit `07a195657329434ec0945db7ff334600df717b59` (2026-10-14, Make static light by dx11) убрал старые R1/R2, xrRenderDX9 и D3D9 RHI; 137 файлов, 19 932 удалённые строки в проверенном срезе render/RHI/EngineAPI. Использовать `07a195657^` для точного предыдущего состояния (он разрешается в локальной истории).
В предыдущей реализации CMakeLists.txt имел IXRAY_USE_R1/R2 (оба ON по умолчанию) — DirectX 9 static/dynamic render. xrRHI/D3D9 содержал 15 файлов. GetAPI выбирал D3D9 либо D3D11. EngineAPI::Initialize пытался R4 → R2 → R1 при ошибке загрузки DLL; это недостаточно для ошибки создания устройства. Существовавшие ресурсы и реализация — база для обратной интеграции, а не предложение откатить весь commit.

**Уточнённая стратегия пользователя:** один общий R4/D3D11 backend с корректной таблицей возможностей GPU и feature level, без DX11 → DX9 трансляции. Для каждого эффекта: если он необязательный и аппаратно недоступен — отключить; если есть совместимый и недорогой аналог — использовать его; если он необходим для базовой отрисовки и аналога нет — только тогда другой backend. Не делать отдельный renderer на каждую версию. Сейчас r4.cpp:1738–1790 подбирает vs/ps/gs 4.0, 4.1, 5.0, compute profile только явно задан для FL11.x; это не доказывает, что все стадии поддерживают FL10.x. Инвентаризировать реальные требования к shader model, форматы/RT/UAV, compute, tessellation, MSAA, depth, swapchain и зависимости эффектов, а не только названия DX11. Централизовать одну систему доступных возможностей, согласовать с конфигом и логом причины отключения. Проверить FL10.0/10.1 через DX11 runtime, FL9.x — оценить лишь при наличии подходящего runtime/драйвера и достаточных возможностей базовой отрисовки. Для несовместимых с базовыми требованиями GPU резервный настоящий DX9/R1 из предыдущей истории, а не обязательное восстановление R2. Исправить обработку отказа CreateDevice (P1), выбор fallback по результату реального создания и проверки устройства, а не по наличию DLL. Тестировать базовую сцену и UI на минимальном профиле, каждый отключаемый эффект и R4 на FL11.x. Не обещать FPS/совместимость до реальных тестов. Исходники не изменять до согласования.

### Updated interpretation: syncSamples=0

Asvort: deliberate workaround for legacy DirectIP synchronization (previously 256 samples and long return wait). The zero count is intentional, not a standalone accidental bug. P2 legacy design debt; keep P1 independent risks (boundedness, queue overflow and thread lifetime). Steam/GNS provides RTT, but engine server clock offset still requires a defined mechanism. clean_sync uses per-tick state machine with 8 actual samples, not a separate blocking thread.

## Render hardware probe / network waiting

#### P1 — поддержка рендера проверяется не на GPU xrEngine/EngineAPI.cpp:218–283

CreateRendererList() предлагает renderer_r4_static и renderer_r4 при perfhud_hack либо std::filesystem::exists(xrRender_R4.dll/.so/.dylib). Это наличие модуля, не поддержка устройства или shader model. InitializeNotDedicated() :99–115 загружает R4, GetAPI():280–283 всегда D3D11. ERHI_API_LAYER (xrRHI/RHIEnums.h:5–9) содержит только D3D11 и NOT_CREATED. Активного DX12 backend, test_hw или GetRendererSupport в проверенном IX-Ray не найдено. Упоминания DX12 в AGS — закомментированные объявления. Статический/динамический R4 — режим освещения, не DX11/DX12.
Фактический hardware D3D11 create: D3D11/Device.cpp:298–312 запрашивает FL 11_1, 11_0, 10_1; AMD AGS GetDX11Device (Drivers/AMDGPUTransferee.cpp:320–370) дополнительно 10_0. Следовательно, feature level в коде есть, но не как единый preflight списка; нет доказательства полной поддержки всех путей на FL 10.x. r4.cpp:1738–1789 подбирает vs/ps/gs_4_0/4_1 или _5_0; compute выбирается _5_0 для 11.x. dxRenderDeviceRender.cpp:432–435 HWSupportsShaderYUV2RGB возвращает true; это не проба пиксельного шейдера. Не требовать 11_1 вместо 11_0 без причины; отдельно проверять необязательные возможности/режимы. Проверка текущего GPU и запуск не проводились.

#### P1 — неуспешное создание GPU не проходит вверх по цепочке xrRHI/D3D11/Device.cpp:19–21,305–331

```cpp
D3D_FEATURE_LEVEL CurLevel;
HRESULT R = D3D11CreateDeviceAndSwapChain(..., &CurLevel, &HWRenderContext);
FeatureLevel = CurLevel;
if (FeatureLevel == D3D_FEATURE_LEVEL_11_1)
    R_CHK(HWRenderContext->QueryInterface(...));
if (FAILED(R)) { ... return false; }
```

Проверка HRESULT происходит после чтения потенциально незаполненного CurLevel и обращения к HWRenderContext. Дальше даже возвращённый false теряется: InternalDevice11 constructor :21 игнорирует CreateD3D11(), CRHI::CreateDevice (RHI.cpp:81–94) создаёт cache/state manager и возвращает ненулевой объект, Device_create_render.cpp:298–303 игнорирует результат и возвращает true. x_ray.cpp:112–116 формально проверяет флаг, который не отражает реальное создание устройства, в SHIPPING R_ASSERT ещё и отключён. Editor InitRenderDeviceEditor:79–82 проверяет лишь ненулевой wrapper. Blame 15dd504887 (ForserX, 2025-09-25). AMD GetDX11Device :366–372 возвращает поля ReturnedParams без явной проверки результата вызова AGS; проверить и эту ветку. Аудит: ранняя проверка HRESULT и валидности интерфейсов, единый результат и согласованный minimum feature level; не переписывать сейчас.

#### Архитектурный ориентир: clean_sync (Anomaly/Monolith) Подтверждено в локальной ветке origin/clean_sync 4473278d820c6185f62e5a88d16ccce4499e3f55

В прежнем движке действительно сделан preflight: src/Layers/xrRender/render_support.cpp экспортирует GetRendererSupport(HMONITOR), выбирает hardware adapter и пробует создание реального DX11 устройства, проверяет IDXGIFactory2/4 для конкретного swap-chain. src/Layers/xrRenderDX11/dx11Device.h: CreateRendererDevice требует FL 11_0, GetRendererDeviceInterfaces проверяет device/context и ID3D11Device1/Context1; ProbeD3D11Adapter использует ту же функцию, исключает программный fallback кроме явно выбранного REF. EngineAPI.cpp:87 получает export. Для IX-Ray можно учесть принцип единого probe/create и доступность API, но не переносить файлы старого движка вслепую: у него иные требования к интерфейсам. Только ссылка для будущего обсуждения.

#### P1 — ложное завершение синхронизации времени src/xrNetServer/BaseClient.cpp:12,183–269

```cpp
static const int syncSamples = 0;
...
while (net_DeltaArray.size() == old_size && ... < 5000)
    Sleep(1);
if (net_DeltaArray.size() >= syncSamples) {
    net_Syncronised = true;
    net_TimeDelta = net_TimeDelta_Calculated;
    return true;
}
```

Условие >=0 истинно даже без ответа. После потери единственного ping — ожидание до 5000мс и формальная успешная синхронизация без пробы. При failed SendPingMessage worker выходит false, но caller (Level_network.cpp:523–531) ждёт только net_Syncronised или Disconnect, отдельный дедлайн не виден; может зависнуть, пока соединение не разорвётся. Высокоприоритетный background thread создаётся для фактически одной пробы (из-за syncSamples=0). Ping здесь не просто статистика: _Recieve():305–310 оценивает смещение часов через round trip, timeServer() использует net_TimeDelta; не удалять обмен только потому что Steam уже сообщает RTT. Blame syncSamples=0: 79524e56aa (2025-07-31).

#### P1 — состояние, поток и граница очереди BaseClient.h:14–34,53–65 / SteamNetClient.cpp:140–164

- syncQueue: table[512], push :write оборачивается, но if(count <= syncQueueSize) count++ позволяет count=513; Sync_Average():275–285 проходит table..table+count и читает вне массива. Для обычной одной пробы скрыто, но при последовательных полученных ответах предел нарушается. Проверить 511/512/513 и повторную синхронизацию.

- net_Syncronised/net_Disconnected/net_Connected — обычные поля, net_DeltaArray и time offsets — не синхронизированные в определениях; worker читает их параллельно receive-thread, который push/Sync_Average, и main thread ждёт флаг. Sleep не является синхронизацией памяти. Проверить действительные lock/atomic инварианты всей цепочки.

- thread_spawn(client_sync_thread,...) :194 не сохраняет handle; SteamNetClient::DestroyConnection обнуляет m_pInterface, закрывает соединение и join только m_hClientThread. Sync_Thread проверяет connection и затем вызывает SendPingMessage/GetPendingMessagesCount без показанного общего lock; потенциально гонка жизненного цикла при disconnect. Команда console_commands_mp.cpp:190 также может запустить net_Syncronize. Требуется единый owner и отмена/завершение, не механическая замена Sleep.

#### P2 — активные Sleep(5/1) в сетевых путях 11 ожиданий, классификация

- Level_network.cpp:458 — ожидание имени с deadline; :474 — ClientReceive/Flush затем Sleep(5) перед UpdateRemoteServer; добавляет latency одного цикла, но не на каждый игровой пакет; :524 — polling результата sync с Sleep(1), без собственного deadline. Замена должна сохранить прокачку транспорта и отмену.

- Level_network_map_sync.cpp:67 — Sleep(5) при неизвестном map response, timeout :56 считается числом вызовов (1000 итераций), не временем. При загрузке кадрами реально может быть намного больше 5 секунд. Учитывать прошедшее время. :112 Sleep закомментирован.

- Level_network_start_client.cpp:204,206 — два блокирующих while Sleep(5), во втором ClientReceive; нет проверки disconnect/deadline внутри обоих показанных циклов. Проверить дубль фаз Connect2Server и start-client.

- Level_start.cpp:277–285 — main/load thread ждёт async Connect до 15 мс на кадр с Sleep(1), затем возвращает false. Это осознанный бюджет, а не бесконечный spin; убрать задержку можно только продвинув существующую async state machine.

- BaseClient.cpp:222 — do/while всегда спит 1мс даже когда dwPending уже 0; ожидание полного опустошения очереди без собственного дедлайна. :257 — ожидание ответа с polling. Конкретные кандидаты, профиль/таймаут обязательны.

- SteamNetClient.cpp:195, SteamNetServer.cpp:191 — sleep после polling сообщений и RunCallbacks в отдельных потоках; простое удаление даст busy-spin. Проверить event-driven wake или обоснованную периодику/пакетную выборку, не отключать pacing. В xrServer.cpp активных Sleep(5) в просмотренном снимке нет.

#### clean_sync — полезный ориентир по синхронизации без отдельного worker Локальная ветка 4473278d

src/xrNetServer/NET_Client.cpp:562–593 IPureClient::net_Syncronize() использует состояние EnmConnectionSynchronizing, 8 проб, интервал 100мс, перед отправкой проверяет интерфейс/connection/disconnect и возвращается до следующего тика. Вызовы из Level_network_start_client.cpp:79,186. Не отдельный thread со Sleep; не копировать реализацию целиком, проверить модель GNS/контекст IX-Ray и правила thread ownership. Это архитектурная рекомендация, не перепись. Lua не изучался.


<a id="stringcopies"></a>


## String copies / shared_str

Lexical inventory may contain declarations, comments and required ownership copies; manually verified findings above each list.
**64** strdup / xr_strdup (lexical)
**164** xr_string + c_str (lexical)
**21** xr_strcmp: two c_str operands (lexical)

**Контракт shared_str:** shared_string.h:82,95–98: equal/==/!= сравнивают interned-указатели, operator< тоже сравнивает адрес, а не текст. Пул вычисляет CRC (shared_string.cpp:119–138), поэтому не мутировать его буфер. Если оба операнда shared_str и нужна точная идентичность, использовать equality; для лексикографической сортировки нужен текстовый comparator, для case-insensitive — соответствующая нормализация. Не интернировать временный char* на каждом поиске автоматически.

#### P1 — изменение интернированной строки src/xrEngine/GameFont.cpp:120

```cpp
Data.Name = xr_strdup(xr_strlwr((char*)pSettings->r_string(section, "name")));
```

r_string_nullable возвращает A->second.c_str() (Xr_ini.cpp:1028); Item.second — shared_str (xr_ini.h:14). Здесь сначала cast away const и изменение исходной строки, только затем копия: CRC/таблица интернирования и остальные владельцы могут перестать соответствовать исходным данным. Если имя уже lower-case, эффект может быть незаметен. Проверить порядок копирования/нормализации; не менять данные INI. Data.Name освобождается в деструкторе :161; fallback :123 перезаписывает пустую выделенную строку при наличии такого входа. Blame 7b5df36e0d (ForserX, 2024-03-20). Статический вывод, runtime не тестировался.

#### P2 — полностью бесполезная аллокация src/xrGame/ini_id_loader.h:43–56

```cpp
char* id_str_lwr = xr_strdup(id_str);
strlwr(id_str_lwr);
...
ITEM_DATA item_data(..., T_ID(id_str));
...
xr_free(id_str_lwr);
```

В обеих ветках используется исходный id_str, а не id_str_lwr. Нет наблюдаемой пользы от allocate/lowercase/free на каждой итерации. В истории сама аллокация старая, текущая переработка веток d26ddd2f3c (ForserX, 2023-10-11). Отдельно выяснить ожидаемый регистр ключа; не менять его случайно. Кандидат на удаление лишних трёх строк без изменения нынешнего результата.

#### P2 — две копии на каждое сравнение сортировки src/xrServerEntities/xrServer_Objects_ALife.cpp:217–223

```cpp
std::sort(level_ids.begin(), level_ids.end(), [](shared_str ItemA, shared_str ItemB)
{
    xr_string NameA = ItemA.c_str();
    xr_string NameB = ItemB.c_str();
    return NameA < NameB;
});
```

Два refcount-копирования shared_str параметров и две копии текста на сравнение. При больших строках — аллокации, при коротких зависит от SSO. Лексикографическое сравнение можно выполнить напрямую по тексту без временных строк, параметры const shared_str&; заменять на shared_str operator< нельзя (адреса). Commit 7466e8c09c (2026-11-09).

#### P2 — копия ради сравнения секции src/xrGame/AnomalyGravity.cpp:242–253

```cpp
xr_string obj_section = obj->cNameSect().c_str();
for (xr_string& section : m_trash_items_sections)
    if (strcmp(obj_section.c_str(), section.c_str()) == 0)
        return true;
```

Исходная строка уже shared_str; временная xr_string копируется для каждого объекта. m_trash_items_sections сейчас xr_vector<xr_string>, строится один раз из INI в :43 и используется при спавне :230. Кандидат: сравнить исходный текст без копирования или хранить interned имена один раз при загрузке и затем сравнивать shared_str == shared_str. Не преобразовывать оба операнда на каждой итерации. Commit f227f4a9e7 (2026-06-29).

#### P2 — INI, повторные поиски и преобразования src/xrCore/Xr_ini.cpp

- Нет активных xr_strdup в Xr_ini.cpp текущего снимка. :1546 сравнивает *it->first и *I.first через xr_strcmp, хотя оба Item.first — shared_str; :825 уже использует equal. Это простая пара для обсуждения (учесть null/empty).

- :926–934 line_exist сначала section_exist (lower_bound), затем r_section (ещё один lower_bound с приведением регистра). :196–203 Sect::line_exist уже выполняет поиск ключа. Проверить сохранение поведения регистра: section_exist сейчас не делает lowercase, а r_section_nullable делает.

- :1519–1534 w_string повторно ищет секцию даже после вставки. Не добавлять ещё helper, использовать уже найденную позицию при сохранении валидности итератора.

- :937–954 DuplicateLineCount строит lowercase xr_string и временный xr_string(L) для map::find. xr_string_map использует std::hash<Key>, std::equal_to<>; не заявлять прозрачный поиск без проверки хешера. Ключи можно нормализовать на границе, но пока не переписывать тип.

- :1956–1975 StashCurrentSection копирует имя и повторно ищет OutputData[CurrentNameStr].SourceFile после try_emplace; готовый OutputIt уже есть. :2222 копирует целую строку, создаёт substr и через .c_str() копирует результат снова; :2232 проверяет ']' только после его использования. Кандидат на один диапазон и ранний guard (не просто заменять аллокации). Blame 451b5f4d58 (2026-10-21).

- :798 строит строку удаления через substr и конкатенацию; это действительная нормализация, не слепо удалять. :819 хранит собственный ключ map, необходимая копия при первом добавлении.

#### P2/P3 — LocatorAPI / владение строками LocatorAPI.cpp и LocatorAPI_defs.cpp

- LocatorAPI.cpp:1880–1894 file_find_it копирует InputPath в stack buffer, затем ещё раз из Platform::ValidPath(file_name). Windows ValidPath возвращает входной указатель без изменения (OSFile.h:21), второй вызов копирует тот же буфер; Linux/Mac/BSD могут нормализовать путь. Проверить кроссплатформенный контракт, не заменять всё прямым указателем.

- LocatorAPI_defs.cpp:9–16 FS_File принимает xr_string по значению, передаёт lvalue в set по значению, затем присваивает name = nm. Последовательность создаёт дополнительные копии; name владеет строкой и переводится в lower-case. Пересмотреть передачу/перемещение без изменения интерфейса.

- LocatorAPI.cpp:197/224/820/935/1182/1208/2053/2121/2205 выделяют долгоживущие имена файлов, ключи alias или выходные списки. Это не временные копии только для сравнения. В :185–197 существующий ключ уже переиспользуется.

- FS_Path::_set:92–109 сознательно откладывает освобождение старых указателей в m_Retired до деструктора :69–72; проверить частоту изменений и безопасность многопоточного времени жизни, не удалять m_Retired механически.

- shared_string.h:111, character_info.cpp:103–106, specific_character.cpp:170–186 — временная mutable копия нужна для lower-case перед повторным интернированием; возможна оптимизация, но не изменение исходного shared_str.

#### Не считать мусором Level_network — deferred event и копии

Level_network_messages.cpp:279 передаёт xr_strdup(saved_name) в Game:QuickLoad. saved_name — локальный стековый буфер :272, отложенное событие переживает функцию; GamePersistent.cpp:964 освобождает строку. Level.cpp:732–744 передаёт две копии в KERNEL:start, EngineApp.cpp:109–110 их освобождает. Удалять копии нельзя без альтернативного владения данными события; тут не сравнение. Схожая ситуация с xr_strdup в UI favorites, именах файлов и long-lived raw pointers.

#### strdup / xr_strdup (lexical) — 64 lines

```cpp
src/xrCore/EventAPI.cpp:44:	Name=xr_strdup(S); 
src/xrCore/FormatParsers/XML/Expression.cpp:222:        m_dbgCompileError = xr_strdup(Other.m_dbgCompileError);
src/xrCore/FormatParsers/XML/Expression.cpp:1060:    m_dbgCompileError = xr_strdup(reason);
src/xrCore/Kernel/CPU.cpp:223:	startup->name = xr_strdup((char*)name);
src/xrCore/LocatorAPI.cpp:197:		desc.name = xr_strdup(TempPath.c_str());
src/xrCore/LocatorAPI.cpp:224:			desc.name			= xr_strdup(path);
src/xrCore/LocatorAPI.cpp:820:	pathes.insert(std::make_pair(xr_strdup("$fs_root$"), path));
src/xrCore/LocatorAPI.cpp:935:			I = pathes.insert(std::make_pair(xr_strdup(id), P));
src/xrCore/LocatorAPI.cpp:1182:			dest->push_back(xr_strdup(entry_begin));
src/xrCore/LocatorAPI.cpp:1208:			dest->push_back	(xr_strdup(entry_begin));
src/xrCore/LocatorAPI.cpp:2053:		new_desc.name	= xr_strlwr(xr_strdup(dest));
src/xrCore/LocatorAPI.cpp:2121:	descriptor.name = previous.HasPreviousFile ? previous.PreviousFile.name : xr_strdup(normalized.c_str());
src/xrCore/LocatorAPI.cpp:2205:	pathes.insert(std::make_pair(xr_strdup(path_alias), P));
src/xrCore/LocatorAPI_defs.cpp:32:	char* Result = xr_strdup(Path);
src/xrCore/LocatorAPI_defs.cpp:55:	m_DefExt		= _DefExt?xr_strlwr(xr_strdup(_DefExt)):nullptr;
src/xrCore/LocatorAPI_defs.cpp:56:	m_FilterCaption	= _FilterCaption?xr_strlwr(xr_strdup(_FilterCaption)):nullptr;
src/xrCore/LocatorAPI_defs.cpp:57:	m_Add			= _Add?xr_strlwr(xr_strdup(_Add)):nullptr;
src/xrCore/LocatorAPI_defs.cpp:58:	m_Root			= _Root?xr_strlwr(xr_strdup(_Root)):nullptr;
src/xrCore/LocatorAPI_defs.cpp:78:	LPSTR			NewAdd = xr_strlwr(xr_strdup(add));
src/xrCore/Platform/Windows/OSFile.cpp:38:	ofn.lpstrDefExt = xr_strdup(ANSI_TO_TCHAR(P->m_DefExt));
src/xrCore/Platform/Windows/OSFile.cpp:39:	ofn.lpstrFile = xr_strdup(ANSI_TO_TCHAR(buffer));
src/xrCore/Platform/Windows/OSFile.cpp:41:	ofn.lpstrFilter = xr_strdup(ANSI_TO_TCHAR(flt));
src/xrCore/Platform/Windows/OSFile.cpp:47:	ofn.lpstrInitialDir = xr_strdup(ANSI_TO_TCHAR(path));
src/xrCore/Save/SaveObject.cpp:383:		Value = xr_strdup(temp.size() ? temp.c_str() : "");
src/xrCore/memory/xrMemory.cpp:88:char* xr_strdup(const char* string)
src/xrCore/memory/xrMemory.cpp:99:wchar_t* xr_strdup(const wchar_t* string) {
src/xrCore/memory/xrMemory.h:62:XRCORE_API	char* 	xr_strdup	(const char* string);
src/xrCore/memory/xrMemory.h:63:XRCORE_API	wchar_t* 	xr_strdup	(const wchar_t* string);
src/xrCore/shared_string.h:111:IC void	xr_strlwr(shared_str& src) { if (*src) { LPSTR lp = xr_strdup(*src); xr_strlwr(lp); src = lp; xr_free(lp); } }
src/xrCore/xrAddons.cpp:366:			Desc.wrap = xr_strdup(TempPath.c_str());
src/xrCore/xr_trims.cpp:162:        if (xr_strlen(T)) lst.push_back(xr_strdup(T));
src/xrEngine/Device_create_render.cpp:70:		vid_mode_token[i].name = xr_strdup(*_tmp[i]);
src/xrEngine/EngineAPI.cpp:226:		vid_quality_token[0].name = xr_strdup("renderer_r1");
src/xrEngine/EngineAPI.cpp:256:			_tmp.push_back(xr_strdup("renderer_r4_static"));
src/xrEngine/EngineAPI.cpp:257:			_tmp.push_back(xr_strdup("renderer_r4"));
src/xrEngine/EngineApp.cpp:359:		LI.folder = xr_strdup(folder);
src/xrEngine/GameFont.cpp:120:		Data.Name = xr_strdup(xr_strlwr((char*)pSettings->r_string(section, "name")));
src/xrEngine/GameFont.cpp:123:		Data.Name = xr_strdup(section);
src/xrEngine/GameFont.cpp:126:	Data.Shader = xr_strdup(pSettings->r_string(section, "shader"));
src/xrEngine/GameFont.cpp:130:		Data.Style = xr_strdup(pSettings->r_string(section, "style"));
src/xrEngine/XR_IOConsole_UI.cpp:114:			FavCommands.push_back(xr_strdup(Cmd->Name()));
src/xrEngine/XR_IOConsole_UI.cpp:319:		ImGuiConsoleDebugVarsSavedFavs.push_back(xr_strdup(Line));
src/xrEngine/ai_script_lua_extension.cpp:179:	LPSTR			S2	= xr_strdup(caNamespaceName);
src/xrEngine/string_table.cpp:103:			languages_token[i].name = xr_strdup(_GetItem(languages.c_str(), i, tmp));
src/xrEngine/xr_ioc_cmd.cpp:444:			g_pEventManager->Event.Defer	("KERNEL:start_mp_demo",u64(xr_strdup(op_demo)),0);
src/xrEngine/xr_ioc_cmd.cpp:447:			g_pEventManager->Event.Defer	("KERNEL:start",u64(xr_strlen(op_server)?xr_strdup(op_server):nullptr),u64(xr_strdup(op_client)));
src/xrEngine/xr_ioc_cmd.h:824:			CCC_String* new_cmd = new CCC_String(command_name, xr_strdup(default_value), _size);
src/xrGame/GamePersistent.cpp:916:				g_pEventManager->Event.Defer("KERNEL:start", size_t(xr_strdup(_Trim(o_server))), size_t(xr_strdup(_Trim(o_client))));
src/xrGame/GamePersistent.cpp:917:				g_pEventManager->Event.Defer("GAME:demo", size_t(xr_strdup(_Trim(o_demo))), u64(o_time));
src/xrGame/Level.cpp:732:			server_options = xr_strdup(*m_caServerOptions);
src/xrGame/Level.cpp:735:			server_options = xr_strdup("");
src/xrGame/Level.cpp:739:			client_options = xr_strdup(*m_caClientOptions);
src/xrGame/Level.cpp:742:			client_options = xr_strdup("");
src/xrGame/Level_network_messages.cpp:279:							g_pEventManager->Event.Defer	("Game:QuickLoad", size_t(xr_strdup(saved_name)), 0);
src/xrGame/console_registrator_script.cpp:37:	g_pEventManager->Event.Defer	("KERNEL:console", size_t(xr_strdup(string_to_execute)) );
src/xrGame/ini_id_loader.h:43:			char* id_str_lwr = xr_strdup(id_str);
src/xrServerEntities/character_info.cpp:103:			char* buf_str = xr_strdup(char_class);
src/xrServerEntities/object_cloner.h:38:		destination = xr_strdup(source);
src/xrServerEntities/object_cloner.h:186:	p1 = xr_strdup(p0);
src/xrServerEntities/object_loader.h:134:		data							= xr_strdup(*S);
src/xrServerEntities/specific_character.cpp:170:			char* buf_str			= xr_strdup(char_class);
src/xrServerEntities/specific_character.cpp:183:	char* buf_str = xr_strdup(team);
src/xrServerEntities/xrServer_Object_Base.cpp:81:	s_name_replace				= nullptr;			//xr_strdup("");
src/xrServerEntities/xrServer_Object_Base.h:148:virtual void			set_name_replace		(const char* s) override {xr_free(s_name_replace); s_name_replace = xr_strdup(s);};
```

#### xr_string + c_str (lexical) — 164 lines

```cpp
src/xrCore/FS.h:51:	IC void			w_stringZ(const xr_string& p)	{	w(p.c_str()?p.c_str():"",(u32)p.size());w_u8(0);	}
src/xrCore/FileSystem.cpp:287:	xr_string backup_fn = EFS.ChangeFileExt(fn, ext.c_str());
src/xrCore/IniReadAhead.cpp:99:		xr_string Key = MakeKey(Item->Path.c_str());
src/xrCore/Kernel/Trace/TraceRecorder.h:80:		return xr_string(std::to_string(Value).c_str());
src/xrCore/Kernel/profiler.h:28:#	define PROF_TAG(Name, Value) if (g_TraceRecorder.HasChannel(Trace::ChannelCpu)) { g_TraceRecorder.ScopeText(xr_string(Name).append(": ").append(Trace::TagValue(Value)).c_str()); }
src/xrCore/LocatorAPI.cpp:787:			xr_string StrPath = TryPath.parent_path().generic_string().c_str();
src/xrCore/LocatorAPI.cpp:1013:				const xr_string AnsiFile = Platform::UTF8_to_CP1251(file.c_str());
src/xrCore/Save/SaveObject.cpp:48:		xr_string Top = _debugTopChunkNamesQueue.front().c_str();
src/xrCore/Save/SaveVariables.h:469:	CSaveVariableString(const xr_string& Value) : _value(Value.c_str()) {}
src/xrCore/Save/SaveVariables.h:473:	void SetValue(const xr_string& Value) { _value = Value.c_str(); }
src/xrCore/Save/SaveVariables.h:501:	CSaveVariableStringLong(const xr_string& Value) : _value(Value.c_str()) {}
src/xrCore/Save/SaveVariables.h:505:	void SetValue(const xr_string& Value) { _value = Value.c_str(); }
src/xrCore/Xr_ini.cpp:244:		VERIFY2(IsSameData(DATA, Check.DATA), (xr_string("Ini memory cache differs from a fresh parse: ") + xr_string(Text.data(), std::min<size_t>(Text.size(), 128))).c_str());
src/xrCore/Xr_ini.cpp:275:		VERIFY2(IsSameData(DATA, Check.DATA), (xr_string("Ini read-ahead differs from a fresh parse: ") + szFileName).c_str());
src/xrCore/Xr_ini.cpp:403:			// Msg("%s has dltx_listmode %s", I.first.c_str(), xr_string(1, dltx_listmode).c_str());
src/xrCore/Xr_ini.cpp:407:				xr_string SplitString(SectionIt->second.c_str());
src/xrCore/Xr_ini.cpp:447:				SectionIt->second = xr_string().Join(SectionItemsList.begin(), SectionItemsList.end(), ',').c_str();
src/xrCore/Xr_ini.cpp:477:	std::pair<xr_string, Sect> CurrentSecPair(SectName, Sect(SectName.c_str()));
src/xrCore/Xr_ini.cpp:819:		OverrideModifyListData[xr_string(tgt->Name.c_str())].push_back(I);
src/xrCore/Xr_ini.cpp:1956:			xr_string CurrentNameStr = Current->Name.c_str();
src/xrCore/Xr_ini.cpp:2025:					xr_string AmbiguousName = Match.empty() ? "" : Match[0].str().c_str();
src/xrCore/Xr_ini.cpp:2222:			xr_string SecName = xr_string(LTXHelpStr1).substr(SectionNameStartPos, strchr(LTXHelpStr1, ']') - LTXHelpStr1 - SectionNameStartPos).c_str();
src/xrCore/Xr_ini.cpp:2243:					xr_vector<xr_string>& SectionParents = ParentDataMap[Current->Name.c_str()];
src/xrCore/xrAddons.cpp:82:        xr_string Name = Yaml.GetStringRoot(Root, "name", RootDir.filename().string().c_str());
src/xrCore/xrAddons.cpp:110:            xr_string S = Script.c_str();
src/xrEngine/Environment.cpp:170:			xr_string NameStr = sect.Name.c_str();
src/xrEngine/ObjectDump.cpp:30:	return make_string<xr_string>("object name: %s, section name: %s, visual name: %s \n", obj->cName().c_str(), obj->cNameSect().c_str(), obj->Visual() ? obj->cNameVisual().c_str() : "none");
src/xrEngine/ObjectDump.cpp:45:		buf += (make_string<xr_string>(" \n %d, time: %d pos: %s  ", i, svp.dwTime, get_string(svp.vPosition).c_str()));
src/xrEngine/ObjectDump.cpp:48:	return make_string<xr_string>("\n XFORM: %s \n position stack : %s \n,  ", get_string(obj->XFORM()).c_str(), buf.c_str());
src/xrEngine/ObjectDump.cpp:61:	return make_string<xr_string>("\n visual box: %s \n visual center: %s \n visual radius: %f ", get_string(box).c_str(), get_string(c).c_str(), obj->Radius());
src/xrEngine/ObjectDump.cpp:73:	xr_string FirstPart = make_string<xr_string>(" net_ID :%d, bActiveCounter :%d, bEnabled :%s, bVisible :%s, bDestroy :%s, \n net_Local %s, net_Ready :%s, net_SV_Update :%s, crow :%s, bPreDestroy : %s ", props.net_ID, props.bActiveCounter, get_string(bool(!!props.bEnabled)).c_str(), get_string(bool(!!props.bVisible)).c_str(), get_string(bool(!!props.bDestroy)).c_str(), get_string(bool(!!props.net_Local)).c_str(), get_string(bool(!!props.net_Ready)).c_str(), get_string(bool(!!props.net_SV_Update)).c_str(), get_string(bool(!!props.crow)).c_str(), get_string(bool(!!props.bPreDestroy)).c_str());
src/xrEngine/Stats.cpp:405:				xr_string out_txt = (item.name.size() && g_stats_flags.is(st_sound_info_name)) ? item.name.c_str() : "";
src/xrEngine/string_table.cpp:418:			out += translate(line.substr(prev, xr_string::npos).c_str()).c_str();
src/xrGame/ActorAnimation.cpp:768:	const xr_vector<xr_string> CustomAnims = xr_string(m_gunner_anim.c_str()).Split(',');
src/xrGame/AnomalyGravity.cpp:244:	xr_string obj_section = obj->cNameSect().c_str();
src/xrGame/Cinema/CinemaImportV4.cpp:958:		Entries.push_back({ xr_string(Value, static_cast<u32>(First - Value)).c_str(), xr_string(First + 1, static_cast<u32>(Second - First - 1)).c_str() });
src/xrGame/Cinema/CinemaImportV4.cpp:1374:	const xr_string Name = FitName(Platform::ANSI_TO_UTF8(EffectName(Setup.Effect)).c_str());
src/xrGame/Cinema/CinemaOmf.cpp:197:		return CheckMotion((xr_string(Path) + ".omf").c_str(), Bones, Error);
src/xrGame/Cinema/CinemaScene.h:948:	const xr_string_view Path = Effect.size() ? Effect.c_str() : "";
src/xrGame/Cinema/CinemaSceneIo.cpp:58:	if (std::any_of(Lines.begin(), Lines.end(), [&](const xr_string& Line) { return !xr_strcmp(Line.c_str(), Text); }))
src/xrGame/Cinema/CinemaSceneIo.cpp:1871:			Ini.w_string(Section, Line, (xr_string(Arm.Bones[0].c_str()) + ", " + Arm.Bones[1].c_str() + ", " + Arm.Bones[2].c_str()).c_str());
src/xrGame/Cinema/CinemaSceneIo.cpp:1916:		Ini.w_string(Section, Line, (xr_string(Item.Bones[0].c_str()) + ", " + Item.Bones[1].c_str() + ", " + Item.Bones[2].c_str()).c_str());
src/xrGame/Descs/InventoryItemDesc.cpp:126:		for (const auto& Attachment : xr_string(pSettings->r_string(Section, Bone.c_str())).RemoveWhitespaces().Split(','))
src/xrGame/Descs/InventoryItemDesc.cpp:152:			const xr_string Path = Prefix + Name.c_str();
src/xrGame/DofManager.cpp:227:		return shared_str(xr_string(Key.data(), static_cast<u32>(Key.size())).c_str());
src/xrGame/DofManager.cpp:234:			return shared_str(xr_string(Key.data() + Prefix.size(), static_cast<u32>(Key.size() - Prefix.size())).c_str());
src/xrGame/DofManager.cpp:244:				return shared_str(xr_string(Key.data() + 4, static_cast<u32>(Key.size() - 4 - Suffix.size())).c_str());
src/xrGame/DofManager.cpp:281:		return xr_string(Key.data() + 13, Key.size() - 13).c_str();
src/xrGame/DofManager.cpp:416:			const xr_string_view Key = Entry.first.c_str();
src/xrGame/DofManager.cpp:422:					const shared_str Motion = xr_string(Key.data() + 13, static_cast<u32>(Key.size() - 13)).c_str();
src/xrGame/EditorLevel.cpp:226:	xr_string File = LevelName.c_str();
src/xrGame/EncyclopediaCatalog.cpp:121:		const xr_string Next = FirstItem(ReadString(Current.c_str(), Steps[Index].c_str()));
src/xrGame/EncyclopediaCatalog.cpp:194:	const xr_string Translated = Translate(Unit.c_str());
src/xrGame/EncyclopediaCatalog.cpp:225:		const xr_vector<xr_string> Parts = SplitList(ReadString(SchemeSection, Key.c_str()));
src/xrGame/EncyclopediaCatalog.cpp:296:			const xr_string Value = FirstItem(Raw.c_str());
src/xrGame/EncyclopediaCatalog.cpp:697:			const xr_string Key = xr_string(EncyclopediaCatalogConfig::ItemKey) + Item->object().cNameSect().c_str();
src/xrGame/Flamethrower.cpp:156:	TraceManager.Load((xr_string(section)+"_trace").c_str());
src/xrGame/GamePersistent.cpp:1179:		xr_string levelName = g_pStringTable->translate("st_discord_level").c_str();
src/xrGame/ImUtils/Cinema/CinemaEditor.cpp:1131:		FileList.push_back(xr_string("unsaved_") + Core.Data.LevelName.c_str() + " (recovered)");
src/xrGame/ImUtils/Cinema/CinemaInspector.cpp:3743:				LibraryKey = Animation ? xr_string(Runtime->Sources[Code >> 16].Id.c_str()) + "|" + Animation->c_str() : xr_string(Files[Code].c_str());
src/xrGame/ImUtils/Cinema/CinemaViewport.cpp:1582:			Rig.Mirror[Id] = At != xr_string::npos && Rig.Mirror[Id] == BI_NONE ? Bone((Name.substr(0, At) + Side[1] + Name.substr(At + xr_strlen(Side[0]))).c_str()) : Rig.Mirror[Id];
src/xrGame/ImUtils/Cinema/CinemaViewport.cpp:1668:			Ini.w_string("chains", RigChainKeys[Chain], (xr_string(Runtime->BoneName(Links[0])) + ", " + Runtime->BoneName(Links[1]) + ", " + Runtime->BoneName(Links[2])).c_str());
src/xrGame/ImUtils/CinemaFilmMakerEditor.cpp:2203:	return CinemaCheckMotion((xr_string(path) + ".omf").c_str(), bones, error);
src/xrGame/ImUtils/CinemaFilmMakerEditor.cpp:6056:	const xr_string text = value.c_str();
src/xrGame/ImUtils/CinemaFilmMakerEditor.cpp:7155:		xr_string fileName = entry.path().filename().string().c_str();
src/xrGame/ImUtils/CinemaFilmMakerEditor.cpp:7400:		warnings.push_back(xr_string("Scene was saved on level \"") + fileLevel.c_str() + "\", current level is \"" + currentLevel.c_str() + "\": NPC positions may not match this level.");
src/xrGame/ImUtils/CinemaFilmMakerEditor.cpp:7405:		warnings.push_back(xr_string("Scene was saved for platform \"") + filePlatform.c_str() + "\", current platform is \"" + currentPlatform.c_str() + "\": models, animations and items may be missing.");
src/xrGame/ImUtils/CinemaFilmMakerEditor.cpp:7519:			warnings.push_back(xr_string("Model not found for \"") + data.Name + "\": " + (data.Visual.size() > 0 ? data.Visual.c_str() : "<empty>") + " - NPC skipped.");
src/xrGame/ImUtils/CinemaFilmMakerEditor.cpp:7568:					warnings.push_back(xr_string("Item \"") + item.c_str() + "\" is not available in this build - removed from \"" + data.Name + "\".");
src/xrGame/ImUtils/CinemaFilmMakerEditor.cpp:7610:			const xr_string text = value.c_str();
src/xrGame/ImUtils/CinemaFilmMakerEditor.cpp:7656:			const xr_string text = value.c_str();
src/xrGame/ImUtils/CinemaFilmMakerEditor.cpp:7795:			warnings.push_back(xr_string("Particle not found: ") + (particle.Name.size() ? particle.Name.c_str() : "<empty>"));
src/xrGame/ImUtils/CinemaFilmMakerEditor.cpp:7803:				warnings.push_back(xr_string("Broken coordinates for particle \"") + particle.Name.c_str() + "\" - skipped.");
src/xrGame/ImUtils/CinemaFilmMakerEditor.cpp:7819:			warnings.push_back(xr_string("Invalid particle scale: ") + particle.Name.c_str() + " - using default.");
src/xrGame/ImUtils/CinemaFilmMakerEditor.cpp:7827:			warnings.push_back(xr_string("Invalid particle speed: ") + particle.Name.c_str());
src/xrGame/ImUtils/CinemaFilmMakerEditor.cpp:7841:			warnings.push_back(xr_string("Invalid particle modulation: ") + particle.Name.c_str());
src/xrGame/ImUtils/CinemaFilmMakerEditor.cpp:7847:			warnings.push_back(xr_string("Invalid particle timeline: ") + particle.Name.c_str() + " - using defaults.");
src/xrGame/ImUtils/CinemaFilmMakerEditor.cpp:7883:					warnings.push_back(xr_string("Invalid particle wave: ") + particle.Name.c_str());
src/xrGame/ImUtils/CinemaFilmMakerEditor.cpp:8219:			issues.push_back(xr_string("Particle not found: ") + particle.Name.c_str());
src/xrGame/ImUtils/CinemaFilmMakerEditor.cpp:8289:				issues.push_back(xr_string("Master timeline animation unavailable for \"") + data.Name + "\": " + entry.Name.c_str());
src/xrGame/ImUtils/CinemaFilmMakerEditor.cpp:8353:				issues.push_back(xr_string("Item \"") + data.Item.c_str() + "\" was not applied to \"" + data.Name + "\".");
src/xrGame/ImUtils/CinemaFilmMakerEditor.cpp:8489:			const xr_string text = value.c_str();
src/xrGame/ImUtils/CinemaFilmMakerEditor.cpp:8535:			const xr_string text = value.c_str();
src/xrGame/ImUtils/CinemaFilmMakerEditor.cpp:8685:	xr_string defaultName = CinemaFileName(actor->Visual.c_str());
src/xrGame/ImUtils/CinemaFilmMakerEditor.cpp:10015:					xr_string sourcePath = source.Id.c_str();
src/xrGame/ImUtils/DemoRecordEditor.cpp:41:	if (ImGui::SmallButton(("R##" + xr_string(label)).c_str()))
src/xrGame/ImUtils/DofSetup.cpp:261:		return End == xr_string::npos || End < Begin ? xr_string() : xr_string(Text.c_str() + Begin, static_cast<u32>(End - Begin + 1));
src/xrGame/ImUtils/DofSetup.cpp:356:			Console->ExecuteCommand((xr_string(Definition.Key) + " " + Value).c_str(), false);
src/xrGame/ImUtils/DofSetup.cpp:372:			if (Entry.first.size() && Entry.second.size() && (xr_string_view(Entry.first.c_str()).starts_with("ndof_profile_") || Section.Name == "ndof_events"))
src/xrGame/ImUtils/DofSetup.cpp:550:	xr_string Value = Effective(Section, Definition.Key, Default.c_str());
src/xrGame/ImUtils/DofSetup.cpp:663:			if ((!ProfileFilter[0] || Name.find(ProfileFilter) != xr_string::npos) && ImGui::Selectable(Name.c_str(), Name == Profile))
src/xrGame/ImUtils/DofSetup.cpp:962:			ProfileReference(HudSection.c_str(), (xr_string("ndof_profile_") + Event).c_str(), Event);
src/xrGame/ImUtils/DofSetup.cpp:966:			ProfileReference(HudSection.c_str(), (xr_string("ndof_profile_") + Motion).c_str(), "Animation profile");
src/xrGame/ImUtils/HudAdjustManager.cpp:74:	xr_string Name = Visual.c_str();
src/xrGame/ImUtils/HudShellTuner.cpp:1381:		File.w_fvector3(Section, xr_string("additional_shell_dir_").append(Suffix).c_str(), Extra.Direction);
src/xrGame/ImUtils/HudShellTuner.cpp:1382:		File.w_float(Section, xr_string("additional_shell_ejection_speed_").append(Suffix).c_str(), Extra.Speed);
src/xrGame/ImUtils/HudShellTuner.cpp:1383:		File.w_float(Section, xr_string("additional_shell_ejection_dispersion_angle_").append(Suffix).c_str(), Extra.Dispersion);
src/xrGame/ImUtils/HudShellTuner.cpp:1416:		File.w_string(*ReloadShellHudSection, xr_string("shell_eject_").append(*Alias).c_str(), Value.c_str());
src/xrGame/ImUtils/PPEEditor.cpp:1803:					xr_string filter_lower = g_ppe_tex_browser.filter.c_str();
src/xrGame/ImUtils/PlacementPanel.cpp:545:				Send(Index, (xr_string("name ") + Platform::UTF8_to_CP1251(Name)).c_str());
src/xrGame/ImUtils/SearchManager.cpp:129:							const xr_string_view name = object->cName().c_str();
src/xrGame/ImUtils/SearchManager.cpp:130:							const xr_string translated_name = Platform::ANSI_TO_UTF8(g_pStringTable->translate(game_object->Name()).c_str());
src/xrGame/ImUtils/SearchManager.cpp:154:						xr_string name = object->cName().c_str();
src/xrGame/ImUtils/SearchManager.cpp:211:							const xr_string translated_name = Platform::ANSI_TO_UTF8(g_pStringTable->translate(name).c_str());
src/xrGame/ImUtils/SpawnManager.cpp:254:		xr_string_view name = sect.Name.c_str();
src/xrGame/ImUtils/SpawnManager.cpp:1530:			xr_string lowerTranslated = xr_strlwr_rus(g_pStringTable->translate(rawName).c_str());
src/xrGame/ImUtils/WeaponCustomize.cpp:170:		return IsUTF8(Name.c_str()) ? xr_string(Name.c_str()) : Platform::ANSI_TO_UTF8(Name.c_str());  
src/xrGame/ImUtils/WeaponCustomize.cpp:392:	ImGui::InputTextWithHint("##build_name", xr_string(weapon->object().cNameSect_str()).append("_build").c_str(), BuildName, sizeof(BuildName));
src/xrGame/ImUtils/WeaponCustomize.cpp:398:		FS.update_path(Path, "$game_saves$", xr_string(Name).append(".ltx").c_str());
src/xrGame/ImUtils/WeaponCustomize.cpp:409:				const xr_string& Key = Paths[slot.Attached] = Parent.empty() ? xr_string(slot.Bone.c_str()) : xr_string(Parent).append("/").append(slot.Bone.c_str());
src/xrGame/LevelInspector.cpp:772:					xr_string Snapshot = selected_info_str.c_str();
src/xrGame/LevelInspector.cpp:3050:						xr_string buff = line.second.c_str();
src/xrGame/MainMenu.cpp:178:static xr_string StrMainMenu = g_pStringTable->translate("st_discord_menu").c_str();
src/xrGame/PlayerHudIK.cpp:284:	return xr_string_view(Motion.c_str()).starts_with("anm_idle");
src/xrGame/PlayerHudIK.cpp:2994:		const xr_string_view mark_name = marks.name.c_str();
src/xrGame/PlayerHudIK.cpp:3178:		const xr_string names = pSettings->read_if_exists<str_c>(item->m_sect_name, "empty_shot_trigger_bones", def_bones.c_str());
src/xrGame/Vehicles/Car/CarUI3D.cpp:79:		const xr_string Normalized = NormalizeToken(TextureName.c_str());
src/xrGame/Vehicles/Car/CarUI3D.cpp:138:				const xr_string Lower = NormalizeToken(Requested.c_str());
src/xrGame/Vehicles/Car/CarUI3DManager.cpp:156:	xr_string Key = Def.Shader.c_str() ? Def.Shader.c_str() : "";
src/xrGame/Weapon.cpp:779:		if (MeshKey.size() <= Prefix.size() || !xr_string_view(MeshKey.c_str()).starts_with(Prefix))
src/xrGame/Weapon.cpp:888:		if (!Key.size() || !Value.size() || !xr_string_view(Key.c_str()).starts_with(Prefix))
src/xrGame/Weapon.cpp:895:		xr_string(Value.c_str()).Split(Pairs, ',');
src/xrGame/Weapon.cpp:3542:	const xr_string ShowField = xr_string("show_bones_with_scope_") + Scope.c_str();
src/xrGame/Weapon.cpp:3543:	const xr_string HideField = xr_string("hide_bones_with_scope_") + Scope.c_str();
src/xrGame/Weapons/Components/HudCartridges.cpp:21:		const xr_string Name = Key.c_str();
src/xrGame/alife_object.cpp:59:            const auto it = spawned.find(shared_str(xr_string(path.c_str(), slash - path.c_str()).c_str()));
src/xrGame/inventory_item.h:276:		xr_string Path = Section.c_str();
src/xrGame/player_hud.cpp:86:		xr_string res = data.first.c_str();
src/xrGame/player_hud.cpp:657:		if (Key.size() && Value.size() && xr_string_view(Key.c_str()).starts_with("additional_shell_point_"))
src/xrGame/player_hud.cpp:3959:	xr_string prefix = motion.c_str() != nullptr ? motion.c_str() : "";
src/xrGame/space_restriction_manager.cpp:202:	xr_vector<xr_string> restriction_items = xr_string(restrictions.c_str()).Split(',');
src/xrGame/space_restriction_manager.cpp:221:	xr_string current_str(restrictions.c_str());
src/xrGame/space_restriction_manager.cpp:222:	xr_string update_str(update.c_str());
src/xrGame/space_restriction_manager.cpp:268:	xr_vector<xr_string> original = xr_string(restrictions.c_str()).Split(',');
src/xrGame/space_restriction_manager.cpp:269:	xr_vector<xr_string> to_remove = xr_string(update.c_str()).Split(',');
src/xrGame/ui/PdaRecords.cpp:359:			xr_string Text = Line.Actor ? YouLabel.c_str() : Contact.Name.c_str();
src/xrGame/ui/UIActiveTaskCard.cpp:217:	const xr_string Label = LabelId.size() ? g_pStringTable->translate(LabelId).c_str() : "";
src/xrGame/ui/UIActiveTaskCard.cpp:346:	xr_string Result = LevelName.size() ? g_pStringTable->translate(LevelName).c_str() : "";
src/xrGame/ui/UIItemParam.cpp:41:		Node = Xml.NavigateToNode((xr_string("static_") + Section).c_str());
src/xrGame/ui/UIItemParam.cpp:51:		XML_NODE* TemplateNode = Xml.NavigateToNode((xr_string("param_templates:") + TemplateName).c_str());
src/xrGame/ui/UIItemParam.cpp:151:	PositiveTexture = Xml.Read((xr_string(Buffer) + ":texture").c_str(), 0, "");
src/xrGame/ui/UIKeyBinding.cpp:62:			xr_string caption			= g_pStringTable->translate(captionId).c_str();
src/xrGame/ui/UIMapInfo.cpp:75:		xr_string S				= g_pStringTable->translate(map_name).c_str();
src/xrGame/ui/UINewsItemWnd.cpp:438:	xr_string str = timeStr.c_str();
src/xrGame/ui/UINewsItemWnd.cpp:459:	xr_string outText = newsData.news_text.c_str(); 
src/xrGame/ui/UINewsItemWnd.cpp:465:		outText += xr_string(newsData.news_text.c_str()).substr(19);
src/xrGame/ui/UINewsItemWnd.cpp:553:		xr_string str = timeStr.c_str();
src/xrGame/ui/UIPdaRecordsWnd.cpp:738:			const xr_string Hint = PdaRecordsWndHelpers::ParseText(Entry->Title.c_str());
src/xrGame/ui/UIPdaRecordsWnd.cpp:854:	xr_string Key = Category ? Category->Id.c_str() : "";
src/xrGame/ui/UIPdaWnd.cpp:197:    const xr_string translatedLevel = *g_pStringTable->translate(levelId.c_str());
src/xrGame/ui/UIPersonalSpotsWnd.cpp:426:	xr_string Result = LevelName.size() ? g_pStringTable->translate(LevelName).c_str() : "";
src/xrGame/ui/UITaskJournalWnd.cpp:1000:	xr_string Result = Date.c_str();
src/xrGame/ui/UITaskJournalWnd.cpp:1155:	const xr_string TitleText = g_pStringTable->ParseStringFromScript(Task->m_Title).c_str();
src/xrGame/xrGame.cpp:182:			Writer->w_string((xr_string("S\t") + Schema.Name + "\t" + Schema.Owner + "\t" + Schema.Bases).c_str());
src/xrGame/xrGame.cpp:186:				Writer->w_string((xr_string("F\t") + Schema.Name + "\t" + Info.Key + "\t" + Info.Type + "\t" + (Info.Required ? "1" : "0") + "\t" + Info.If + "\t" + (Info.Nested ? "1" : "0")).c_str());
src/xrServerEntities/xrServer_Objects_ALife.cpp:219:		xr_string NameA = ItemA.c_str();
src/xrServerEntities/xrServer_Objects_ALife.cpp:220:		xr_string NameB = ItemB.c_str();
src/xrServerEntities/xrServer_Objects_ALife_Monsters.cpp:544:		xr_string subset = m_character_name_raw.c_str() + xr_strlen(gen_name);
src/xrServerEntities/xrServer_Objects_Alife_Smartcovers.cpp:399:	m_editor_npc = HasNpc ? make_string<xr_string>("%s (%u)", Npc.Npc.c_str(), NpcCount) : xr_string();
src/xrServerEntities/xrServer_Objects_Alife_Smartcovers.cpp:416:			m_draw_error = make_string<xr_string>("loophole [%s] has no idle animation (actions.idle.animations.idle)", Helper.string_identifier.c_str());
src/xrServerEntities/xrServer_Objects_Alife_Smartcovers.cpp:433:			const xr_string State = (UseNpc && !Npc.State.empty()) ? Npc.State : xr_string(m_description.c_str());
src/xrServerEntities/xrServer_Objects_Alife_Smartcovers.cpp:570:		m_draw_error			= make_string<xr_string>("no description [%s] in smart_covers.descriptions", m_description.c_str());
src/xrServerEntities/xrServer_Objects_Alife_Smartcovers.cpp:613:			m_draw_error		= make_string<xr_string>("loophole of [%s] has no id, fov_position, fov_direction or enter_direction", m_description.c_str());
src/xrServerEntities/xrServer_Objects_Alife_Smartcovers.cpp:671:		m_draw_error			= make_string<xr_string>("[%s] has no usable loopholes", m_description.c_str());
```

#### xr_strcmp: two c_str operands (lexical) — 21 lines

```cpp
src/xrCore/FormatParsers/XML/Expression.cpp:889:            Result = ExpressionVarVariadic(xr_strcmp(Left.Str.c_str() ? Left.Str.c_str() : "",
src/xrCore/LocatorAPI_defs.h:94:	bool 		operator<	(const FS_File& _X) const	{return xr_strcmp(name.c_str(),_X.name.c_str())<0; }
src/xrCore/xrCore.h:129:	return xr_strcmp(left.c_str(), right.c_str()) == 0;
src/xrEngine/string_table.cpp:171:		xr_strcmp(pData->m_sLanguage.c_str(), pData->m_sFallbackLanguage.c_str()) != 0)
src/xrGame/EncyclopediaCatalog.cpp:813:			return xr_strcmp(Left.Title.c_str(), Right.Title.c_str()) < 0;
src/xrGame/ImUtils/Cinema/CinemaInspector.cpp:3181:		return IsCameraA != IsCameraB ? IsCameraA : xr_strcmp(A->Name.c_str(), B->Name.c_str()) < 0;
src/xrGame/ImUtils/CinemaFilmMakerEditor.cpp:1857:		if (xr_strcmp(actor.Animated->LL_MotionsSlot(slot).id().c_str(), source.Id.c_str()) == 0) return true;
src/xrGame/ImUtils/CinemaFilmMakerEditor.cpp:1890:		if (motions.motion_map() == nullptr || xr_strcmp(motions.id().c_str(), sourceId.c_str()) != 0)
src/xrGame/ImUtils/CinemaFilmMakerEditor.cpp:4442:		return xr_strcmp(left.c_str(), right.c_str()) < 0;
src/xrGame/ImUtils/CinemaFilmMakerEditor.cpp:4495:		return xr_strcmp(left.Section.c_str(), right.Section.c_str()) < 0;
src/xrGame/ImUtils/CinemaFilmMakerEditor.cpp:4567:		return xr_strcmp(left.Id.c_str(), right.Id.c_str()) < 0;
src/xrGame/ImUtils/CinemaFilmMakerEditor.cpp:4576:		if (xr_strcmp(source.Id.c_str(), id.c_str()) == 0)
src/xrGame/ImUtils/CinemaFilmMakerEditor.cpp:4609:		if (xr_strcmp(actor.Animated->LL_MotionsSlot(slot).id().c_str(), loadedSource.c_str()) == 0)
src/xrGame/ImUtils/CinemaFilmMakerEditor.cpp:5010:	return xr_strcmp(left.c_str(), right.c_str()) == 0;
src/xrGame/ImUtils/CinemaFilmMakerEditor.cpp:7173:		return xr_strcmp(left.c_str(), right.c_str()) < 0;
src/xrGame/ImUtils/CinemaFilmMakerEditor.cpp:7398:	if (fileLevel.size() > 0 && xr_strcmp(fileLevel.c_str(), currentLevel.c_str()) != 0)
src/xrGame/ImUtils/CinemaFilmMakerEditor.cpp:7403:	if (filePlatform.size() > 0 && xr_strcmp(filePlatform.c_str(), currentPlatform.c_str()) != 0)
src/xrGame/ImUtils/CinemaFilmMakerEditor.cpp:9846:			const bool selected = actor->ItemSection.size() > 0 && xr_strcmp(actor->ItemSection.c_str(), item.Section.c_str()) == 0;
src/xrGame/ImUtils/Icon3dAdjust.cpp:652:			return xr_strcmp(left.name.c_str(), right.name.c_str()) < 0;
src/xrGame/SelfTest/LevelSelfTests.cpp:2987:	SELFTEST_CHECK(0 == xr_strcmp(restoredLegacy.m_sCharacterProfile.c_str(), original.m_sCharacterProfile.c_str()), "the 32-bit native fields must remain aligned before the trader profile");
src/xrGame/ui/UIActorMenuBase_props.cpp:499:		m_UIPropertiesBox->AddItem(xr_strcmp(Label.c_str(), "st_weapon_customize") ? Label.c_str() : "Customize", nullptr, INVENTORY_CUSTOMIZE);
```

#### P1 — потенциальная ошибка размера буфера xrEngine/xr_ioc_cmd.h:784–828 / CCC_String::FastCommand

```cpp
CCC_String* new_cmd = new CCC_String(command_name, xr_strdup(default_value), _size);
...
strncpy_s(value, size, args, size - 1);
```

xr_strdup выделяет strlen(default_value)+1 (memory/xrMemory.cpp:88–96), но CCC_String хранит независимо переданный _size (по умолчанию 512) как ёмкость и использует его при записи. Если фактический буфер меньше заявленной ёмкости, контракт буфера нарушается. По src нет активного вызова именно CCC_String::FastCommand, поэтому статический потенциальный дефект, не воспроизведённый runtime. В будущем проверить владение и реальную ёмкость буфера; не трогать обычные CCC_String, получающие внешние массивы. Blame :824 — 336814db18 (Aphile, 2026-07-21).

#### P2 — дубли создания/поиска консольных переменных xrEngine/xr_ioc_cmd.h:165,242,310,364,468,531,610,688,762,819

Десять FastCommand: find по имени, если отсутствует new command + зачастую new value, AddCommand, возврат ссылки, иначе unchecked cast. Вызовы float/bool подтверждены (FDemoRecord.cpp:1150, Level_Bullet_Manager.cpp:1641–1652). Commands — map сырых указателей, Destroy():200 только clear, IConsole_Command::~IConsole_Command вызывает RemoveCommand. В данном пути не найдено явного владельца динамически созданного command/value; обычные зарегистрированные команды бывают статическими. Проверить lifetime и конфликт одинакового имени с другим типом, не удалять/освобождать все элементы map подряд. Рассмотреть единое правило регистрации только если оно реально уменьшает существующий код.

#### P2 — поиск и хранение имён избранного xrEngine/XR_IOConsole_UI.cpp:73–114,298–319,361,406–410

FindFavIterator линейно сравнивает текст, FavCommands хранит const char* с xr_strdup при добавлении и xr_free при удалении; при чтении сохранённых настроек :319 строки копируются, при reload :304–309 освобождаются. Копии нужны для времени жизни, а не только сравнения. Возможен владеющий shared_str/строковый контейнер, при котором уже интернированные имена сравниваются через ==; не интернировать каждое char* в цикле. Соблюдать порядок/сохранение избранного.

#### Проверить перед оптимизацией xrEngine/XR_IOConsole.cpp:302–311 RemoveCommand

std::erase_if(Commands, … entry.second == cc) обходит весь map несмотря на существование Name(). Однако CCC_ScriptLuaCommand (console_registrator_script.cpp) хранит OwnedName в derived, а IConsole_Command уничтожается после derived-полей; cName может быть недействительным в базовом деструкторе. Простой find по имени нельзя рекомендовать без гарантии lifetime и учёта alias. Это не подтверждённая избыточность.

#### Консоль: необходимые копии Deferred events

В console_commands.cpp и console_commands_mp.cpp текущего снимка прямых xr_strdup/strdup нет. xr_ioc_cmd.cpp:444,447 — копии локальных буферов для KERNEL:start и KERNEL:start_mp_demo; EngineApp.cpp:109–110,159 освобождает владение. console_registrator_script.cpp:37 сохраняет Lua-строку для KERNEL:console; EngineApp.cpp:130–135 исполняет и освобождает. Не удалять: отложенный вызов переживает источник строки. Заметка по архитектуре INI/LocatorAPI: единый нормализованный ключ, прозрачный lookup по невладеющему представлению, interned shared_str только там, где он переиспользуется. Для сравнения двух уже interned строк использовать const shared_str& и ==; не менять сортировку по тексту на сравнение адресов. Пока только аудит.

#### P1 — восстановление незакрытой кавычки и границы LTX Xr_ini.cpp:141–170,1910–1911,2069–2074,2266–2312

Парсер _parse переключает bInsideSTR на каждой двойной кавычке, без различения экранированных кавычек. При нечётном количестве кавычек в строке LTXLoad временно читает следующие физические строки, добавляет CRLF и повторно парсит накопленный текст. Если встретит следующую закрывающую кавычку до лимита, считает всё многострочным значением; явного распознавания начала следующего key/section внутри цикла нет. При EOF или value_raw.size() >= 4096 вызывает FixQuoteLambda: R_ASSERT2, F->seek(ValueEnd), восстановление LineNumber, resize(InitialValueSize), добавление '"', повторный _parse и лог ! LTX quote fixed. В SHIPPING_BUILD R_ASSERT2 удалён, иначе восстановление зависит от обработки assertion. Исходный .ltx не перезаписывается. Следовательно, автоисправление есть, но не гарантирует корректное определение границ. Commit 451b5f4d58 (Drombeys, 2026-10-21).
Физическая строка читается в динамический RawLine, затем RawLine.size() >= sizeof(LTXHelpStr1)-1 (4095 байт) вызывает Debug.fatal: предел именно 4095, не бесконечное чтение. Продолжение многострочного значения >=4096 вызывает откат/закрытие первой строки, а не сохранение длинной строки целиком. Внутренний _parse(char* dest,const char* src) не получает ёмкость, поэтому не универсально безопасен для других вызовов. Различать 4096 байт, символы UTF-8 и завершающий NUL.

#### P1 — опасность переполнения в сохранении INI Xr_ini.cpp:172–192,843–869,1510–1530

```cpp
string4096 temp,val;
_decorate(val, *item.second);
...
else { *dest++ = *src++; *dest++ = ' '; }
```

_decorate добавляет пробел после каждой незакавыченной запятой, добавляет NUL и не проверяет вместимость dest. Поэтому допустимое при чтении значение может при сохранении расшириться сверх 4096. w_string отдельно передаёт S/L/V в _parse с фиксированными string256 и string4096 без проверки длины входа; это второй потенциальный выход за пределы буфера. :2222 и :2197 обращаются к результату strchr(']') до проверки, а :2232 проверяет только потом. Аудит: зафиксировать безопасное ограничение или динамический буфер, одну нерасширяющую/расширяющую семантику парсера, диагностику незакрытой кавычки с точной строкой и тесты валидного multiline, EOF, соседнего ключа, section header, значения около границ, save/load запятых. Пока не исправлять. Статически подтверждённые небезопасные контракты, не runtime-тест.


<a id="evaluators"></a>


## Evaluator / Useful и константные условия

Имена сами по себе не доказывают дубли. 24 совпадения do_evaluate/is_useful/evaulate в src/xrGame/xrEngine/xrServerEntities/xrPhysics (строки, включая декларации и вызовы). Опечатки evaulate в этом снимке не найдены. Связки do_evaluate/is_useful существовали до 2023.

#### P1 — скрытая взаимная рекурсия CDangerManager::evaluate ↔ CCreature::evaluate

```cpp
// danger_manager.cpp:212
float CDangerManager::evaluate(const CDangerObject& object) const
{
    return m_object->evaluate(this,object);
}
// Creature.cpp:884
float CCreature::evaluate(const CDangerManager* manager, const CDangerObject& object) const
{
    return memory().danger().evaluate(object);
}
```

По умолчанию вызов evaluate на том же менеджере рекурсивно возвращается в себя; CCreature::evaluate для CDangerManager не переопределён в найденных наследниках. Main update danger_manager.cpp:121 использует do_evaluate (реальная оценка :217), поэтому дефект латентный. В enemy/item другая схема: do_evaluate → виртуальный CCreature::evaluate → manager.evaluate (реальная оценка). Для danger перепутаны роли имён. До 2023 обе стороны уже существовали (базовый CustomMonster.cpp:960 и danger_manager.cpp:179–189); не выдавать за свежий AI-slop. В будущем согласовать направление dispatch, сохранить специализированное поведение. Не менять пока.

#### P2 — полезность и оценка: не автоматически дубли CObjectManager / CCreature / NPC

- object_manager_inline.h:41–53 вызывает do_evaluate при выборе кандидата; add:76–87 перед добавлением вызывает is_useful. Эти виртуальные методы предоставляют dispatch через m_object->useful/evaluate, а manager.useful/evaluate — базовое поведение. CAI_Stalker и CBaseMonster/CAI_Rat переопределяют item-оценку; CAI_Stalker также enemy полезность. Удаление промежуточных API способно изменить AI.

- Creature.cpp:859–887 игнорирует переданный manager и берёт memory().item/enemy/danger. Для текущего единственного менеджера это работает, но создаёт скрытую зависимость; не менять автоматически без проверки контекста.

- enemy_manager.cpp:55–69 — is_useful вызывает виртуальную проверку существа, useful вызывает IsUsefulTarget с RequireValidVertex=true; Helpful remembered target (:65) делает RequireValidVertex=false. Это два разных правила (память о позиции вне текущего графа), не один дубликат. monster_enemy_memory.cpp:656–660 вызывает альтернативную проверку после отказа основной при определённых условиях; проверить повторные проверки и callback, но сохранить различие живой/запомненной цели.

- inventory_item.h:167 Useful() без аргумента — CanTake(), другой контракт, не то же самое что useful(manager,object).

#### P1/P2 — повторные проверки, возможно неверный получатель item_manager.cpp / ai_stalker_misc.cpp

- item_manager.cpp:39–65 сначала дереференцирует object, а потом выполняет const_cast и проверку !gameObject; поздняя null-проверка ничего не защищает. :55–57 комментарий говорит не хранить прикреплённые предметы, условие проверяет m_object->H_Parent() (владелец-существо), а не object->H_Parent() (кандидат). Старая логика до 2023; возможное расхождение намерения/реальности, не менять без проверки предметов и транспорта.

- :70–88 две ветви (NPC вне боя и не stalker) повторяют accessible(position) и accessible(vertex); для stalker ещё повтор accessible позиции через inventory_item->object(). При m_stalker он является представлением m_object, а item.object() — кандидата. Verify :104–110 может не совпадать с разрешением исключения для stalker в бою. Commit a332dfadbd (2026-10-02). Не восстанавливать проверки в бою механически; проверить инвариант.

- ai/stalker/ai_stalker_misc.cpp:60–65 после прохождения memory().item().useful(object), где уже проверены cast_inventory_item и useful_for_NPC (item_manager.cpp:63–65), снова проверяет оба. Далее нужен inventory_item для CanTakeItem. Кандидат на упрощение одного повторного условия либо передачу готового типа; не смешивать can_take и CanTakeItem без проверки их различий.

#### Константные условия — проверенные примеры Лексический поиск с маскировкой комментариев/строк

Найдено 30 if с literal true/false/0/1 в src без src/3rd-party и внешних GameSpy libs mp_gpprof; из них 12 в отдельном старом xrGameSpy, 18 в проектном коде/утилитах (включая макрос X_CATCH). Эти совпадения не означают 30 дефектов. AST-скан обнаруживал ложные совпадения из выражений index >= 0 && … при неполном синтаксическом анализе; перепроверено по исходному тексту. while(true), do/while(false) макросы и assert(false && "message") оставлены вне списка ошибок.

- **ai/stalker/ai_stalker_net.cpp:267.** if(true) // g_stalker_activate_animator: else никогда не вызывается; в src extern g_stalker_activate_animator без использования в условии. Удалить мёртвую ветвь только если текущая семантика окончательна; не возвращать флаг без тестов. Blame 7ae1cf6901 (2025-07-31).

- **ai/stalker/ai_stalker_cover.cpp:199.** if(false) /*!m_best_cover_can_try_advance*/ return. Переменная m_best_cover_can_try_advance присваивается на 152,206,238,261, активных чтений не найдено. Старая ветвь до 2023; решить нужен ли флаг и его смысл, не просто вернуть ограничение.

- **GameObject.cpp:1318.** if(0) отключает debug отрисовку OBB; UIDragDropListEx.cpp:607 if(0 && bDebug) отключает debug текст ячейки. Не включать их случайно, кандидат убрать мёртвое тело/подключить существующий debug flag по назначению.

- **HUDManager.cpp:234** if(true /*|| psHUD_Flags...*/) после рабочих проверок HUD; **ui/ServerList.cpp:94** if(true /*m_pAnimation->Done()*/) после флага m_bAnimation. Оба до 2023. Можно убрать лишние обёртки, не менять остальные условия.

- **Vehicles/Helicopter/Helicopter2.cpp:292.** if(true /*!PPhysicsShell()*/) включает блок при смерти NPC. Прежний guard закомментирован; внутри используются physics shell и кости. Проверить инвариант объекта, а не восстановить произвольный старый guard.

- **xrCore/math/_sphere.cpp:98:** if(1) выбирает pivot_mb, else mtf_mb. Это выбор алгоритма, не считать дефектом без проверки причин/производительности.

- **BuilderGame.cpp:87; TerrainGarbageGenerator.cpp:45; r4_rendertarget_phase_combine.cpp:380,404; xrCformConvert/ConverterUI.cpp:227; xrLC/DetailLight/global_calculation_data.cpp:292; global_slots_data.cpp:11; xrLC/Light/Lightmap.cpp:137,179; xrDeflectorLight_Direct.cpp:29.** Всегда срабатывающие блоки (в TerrainGarbageGenerator есть недостижимый else). Низкий приоритет, сохранить исполнение выбранного блока и scope локальных переменных.

- **xrLC/xrLC_Light.h:32** X_CATCH if(0) в debug-макросе — преднамеренная условная компиляция/подстановка, не мёртвый runtime-костыль.

- **ParticleEditorImpl.cpp:641,647,649,651** failed = failed||true → failed = true, без изменения поведения; четыре избыточные операции. Не путать с сравнениями значений == true или == false.

#### Следующий отдельный слой анализа Условия, недостижимость и virtual dispatch

Широкий статический аудит не является доказательством отсутствия тупиков: именованные constexpr/флаги, сложные выражения с побочными эффектами, условия из макросов и повторяющиеся ранние return требуют анализа конкретного потока. Нельзя автоматически менять X && false на false, если X выполняет действие. Код не изменён.


<a id="lambdaaudit"></a>


## Локальные lambda, поиск пути и CMake-платформы

Scope: C++ selected engine modules, AST + lexical references inside nearest compound statement. Отделяем короткие одноразовые обёртки от callback, предикатов и scope guard. Одно место вызова может исполняться тысячи раз в цикле; само inline не даёт ускорения. Макросы, символы с одинаковым именем и неполные тела ограничивают точность, не доказательство авторства ИИ.

### P2 — IGameGraph::Search / SearchNearestVertex

`src/xrEngine/AI/game_graph.cpp:39–174`: DistanceNode (:78–81) имеет единственный call site (:142) внутри цикла; goal vertex(ToID) инвариантен после проверки ID. Можно использовать прямую формулу и стабильный goal point до цикла при гарантированно неизменяемом графе. CalcCost (:73–76,188–191) не использует Node1/Node2, возвращает Edge->distance(); Node/Neighbor нельзя удалять, если используются отдельно. StartIsAccessible (:41,49) всегда true, ветка !StartIsAccessible недостижима. Проверка MaxIterationCount==0 после IsAccessible делает ненужные проверки соседей при исчерпании бюджета; но уже поставленные в очередь вершины могут быть допустимы, не менять семантику прекращения поиска вслепую.
`:116–120` reconstruct path через OutPath.insert(begin(),...) каждый шаг (сдвиг всего префикса, O(L²)), собрать в обратном порядке и один reverse после проверки результатов. `:158,248` sorted xr_vector + upper_bound + insert — вставка O(n) по количеству элементов; сравнить измерениями с priority queue/heap, сохранить порядок при равных cost, stale entries и лимиты. Не переписывать A*/Dijkstra до тестов результатов, детерминизма, отрицательных/нулевых весов и допустимости эвристики. MaxRange (:143) фактически ограничивает дистанцию до цели, проверить контракт вызывающих.
`SearchNearestVertex :176–266`: TempCameFrom только clear/insert/find/update, но реконструкции пути нет; возвращает только Result (215–218). Поэтому весь parent map лишний в данной реализации. `level_graph.cpp:192–289` аналогичный TempCameFrom в ILevelGraph::SearchNearestVertex: проверить отсутствие иных чтений; CalcCostLambda (:219) захватывает DistanceXZ и игнорирует Node1/Node2, возвращает константу для поиска. `graph_abstract_inline.h:218–226` CalcCost пересылает аргументы в get_edge_weight, DistanceNode возвращает 0 с неиспользуемыми Node1/Node2 и [this]; нулевая эвристика допустима для Dijkstra, лишняя обёртка не означает баг. `GOAP/RbmkGoapPlanner.cpp:664–667` CalcCost возвращает 1, все три параметра и [this] не нужны для тела; единичная стоимость действий может быть корректна.

### P1 — перевёрнутый признак failed в инструменте сборки

`src/utils/xrLevelBuilder/xrAI/Spawn/game_spawn_constructor.cpp:320–346` u32 Result; bool failed = game_graph().SearchNearestVertex(..., Result); при true выполняется fallback и лог ошибки, при false копируется потенциально неинициализированный Result. CGameGraph наследует IGameGraph (Graph/game_graph.h), SearchNearestVertex в engine возвращает true только при записи Result. `src/xrGame/alife_update_manager.cpp:443` аналогичный вызов правильно инвертирует !SearchNearestVertex. Статически подтверждённая ошибка контракта; тесты: доступная и недоступная вершина, либо отсутствие целевого уровня; исходники не менять пока.

### P2 — GetAngleCos скопирован трижды

`base_monster_feel.cpp:523–528; pseudo_gigant.cpp:379–385; telekinetic_object.cpp:252–266`: три идентичных локальных [ & ] лямбды без использования внешних переменных, считают dot/(magnitude*magnitude). Во всех случаях сравнивается только знак <0. Если векторы конечны и ненулевые, знаменатель положителен и знак совпадает с dot product; проверка нулевых/невалидных векторов должна сохранять ожидаемое поведение. В telekinetic_object.cpp is_actor_see_monster вообще не используется, ниже повторный hit_dir.dotproduct(Device.vCameraDirection)<0. Это реальная мёртвая локальная переменная и повторное вычисление, не просто форма lambda.

### Что не считать мусором

Все 13 нулевых текстовых ссылок из сканирования оказались объектами scope guard (например xr_scope_exit g/Complete/Guard и scope cleanup в xrCDB/IGame_Level/Box3D/HudShellTuner); их лямбда выполняется деструктором, отсутствие явного вызова — норма. Три signal handler в Windows OSCrash.cpp требуют параметр int signal по сигнатуре callback, даже если он не используется; можно оставить без имени, но не изменять тип функции. Структурные предикаты, сортировки, RAII callbacks не удалять по критерию auto + lambda.

### Build matrix — обязательное ограничение для будущих правок

CMakeLists.txt:4–20 Apple OBJCXX (MacMetalBridge/DXMT), Android использует Linux code paths и отключает некоторые editor/utils/MP; :101–117 отдельные Windows/Linux; src/CMakeLists.txt:36 Linux x86_64 D3DCompiler loader, :40 RHI, :45–50 DS0/R4, :65 Windows crash helper. .github/workflows/build-engine.yml содержит платформенные jobs, в т.ч. macOS. cmake/modules/DXVK.cmake собирает DXVK Native для Linux/SDL3 с enable_d3d9=false, enable_d3d11=true; поддержка D3D9 fallback на Windows не должна незаметно ломать Linux/Android/macOS. Не заменять кроссплатформенные обёртки голыми WinAPI, не смешивать CRT allocators, сохранять exported symbols и ABI. Будущие изменения CMake проверять Windows MSVC, Linux GCC/Clang, отдельно существующие macOS/Android и редакторы/утилиты/сервер по их настройкам. Сборки здесь не запускались.

**1594** all_lambda
**791** named_local
**13** unreferenced
**119** passed_or_other_ref
**8** unused_params
**3** partial_lambda
**16** single_site_short

AST scan: 1578 bracket-containing files; 700 partial trees. Only named local lambda initializers with available body. Signal callbacks and scope guards are not dead code. One call site is not one runtime invocation.

### Verified lexical candidates (32)

| File / lambda | Classification | Body |
| --- | --- | --- |
| src/xrCore/Collision/xrCDB.cpp:818g = [&]() | RAII scope cleanup - keep0 call sites, 0 references; unused: - | {  				stack->Pop();  			} |
| src/xrCore/Collision/xrCDB.cpp:659g = [&]() | RAII scope cleanup - keep0 call sites, 0 references; unused: - | {  		GlobalCollider.stack->Pop();  	} |
| src/xrCore/Collision/xrCDB.cpp:469g = [&]() | RAII scope cleanup - keep0 call sites, 0 references; unused: - | {  		GlobalCollider.stack->Pop();  	} |
| src/xrCore/Collision/xrCDB.cpp:413g = [&]() | RAII scope cleanup - keep0 call sites, 0 references; unused: - | {  		GlobalCollider.stack->Pop();  	} |
| src/xrCore/Collision/xrCDB.cpp:364g = [&]() | RAII scope cleanup - keep0 call sites, 0 references; unused: - | {  		GlobalCollider.stack->Pop();  	} |
| src/xrCore/Collision/xrCDB.cpp:312g = [&]() | RAII scope cleanup - keep0 call sites, 0 references; unused: - | {  		GlobalCollider.stack->Pop();  	} |
| src/xrCore/Collision/xrCDB.cpp:86g = [&]() | RAII scope cleanup - keep0 call sites, 0 references; unused: - | {  				stack->Pop();  			} |
| src/xrCore/Platform/Windows/OSCrash.cpp:326illegal_instruction_handler = [](int signal) | unused-params0 call sites, 1 references; unused: signal | { handler_base("Illegal instruction"); } |
| src/xrCore/Platform/Windows/OSCrash.cpp:324floating_point_handler = [](int signal) | unused-params0 call sites, 1 references; unused: signal | { handler_base("Floating point error"); } |
| src/xrCore/Platform/Windows/OSCrash.cpp:323abort_handler = [](int signal) | unused-params0 call sites, 1 references; unused: signal | { handler_base("Application is aborting"); } |
| src/xrEngine/AI/game_graph.cpp:188CalcCost = [](const CVertex* Node1,const CVertex* Node2, const CEdge* Edge) | single-site-short / unused-params1 call sites, 1 references; unused: Node1, Node2 | {  		return Edge->distance();  	} |
| src/xrEngine/AI/game_graph.cpp:78DistanceNode = [](const CVertex* Node1, const CVertex* Node2) | single-site-short1 call sites, 1 references; unused: - | {  		return Node1->game_point().distance_to(Node2->game_point());  	} |
| src/xrEngine/AI/game_graph.cpp:73CalcCost = [](const CVertex* Node1,const CVertex* Node2, const CEdge* Edge) | single-site-short / unused-params1 call sites, 1 references; unused: Node1, Node2 | {  		return Edge->distance();  	} |
| src/xrEngine/AI/graph_abstract_inline.h:223DistanceNode = [this](const CVertex* Node1,const CVertex* Node2) | single-site-short / unused-params1 call sites, 1 references; unused: Node1, Node2 | {  		return 0;  	} |
| src/xrEngine/AI/graph_abstract_inline.h:218CalcCost = [this](const _vertex_id_type& Node1,const _vertex_id_type& Node2, const_iterator i) | single-site-short1 call sites, 1 references; unused: - | {  		return get_edge_weight(Node1,Node2,i);  	} |
| src/xrEngine/AI/level_graph.cpp:219CalcCostLambda = [DistanceXZ](CVertex* Node1,CVertex* Node2) | single-site-short / unused-params1 call sites, 1 references; unused: Node1, Node2 | {  		return DistanceXZ;  	} |
| src/xrEngine/IGame_Level.cpp:517Complete = [this]() | RAII scope cleanup - keep0 call sites, 0 references; unused: - | { StreamingTaskRunning.store(false, std::memory_order_release); } |
| src/xrGame/Cinema/CinemaCamera.cpp:600IsFree = [&](u8 Row) | single-site-short1 call sites, 1 references; unused: - | { return IsRowFree(Data, IsSettled, Row, Clip.Start, Clip.Length, IsStrict && Pass); } |
| src/xrGame/Cinema/CinemaPlayer.cpp:1278Color = [&](Param Id, const Fvector& Static) | single-site-short1 call sites, 1 references; unused: - | { return Curves::LaneVector(Item.Lanes, Id, Local, Static); } |
| src/xrGame/GOAP/RbmkGoapPlanner.cpp:669DistanceNode = [this,&TargetParameters](FRbmkGoapParameters* CurrentNode) | single-site-short1 call sites, 1 references; unused: - | {  		return CurrentNode->NotContradict(*TargetParameters,this)?0:1;  	} |
| src/xrGame/GOAP/RbmkGoapPlanner.cpp:664CalcCost = [this](FRbmkGoapParameters* Node1,FRbmkGoapParameters* Node2,FRbmkGoapAction* Action) | single-site-short / unused-params1 call sites, 1 references; unused: Node1, Node2, Action | {  		return 1;  	} |
| src/xrGame/ImUtils/HudShellTuner.cpp:1799Pop = [] | RAII scope cleanup - keep0 call sites, 0 references; unused: - | { ImGui::PopID(); } |
| src/xrGame/ImUtils/HudShellTuner.cpp:1300Cleanup = [&] | RAII scope cleanup - keep0 call sites, 0 references; unused: - | { fs::remove(Temp, Error); } |
| src/xrGame/PlayerHudIK.cpp:2664angle = [](const Fquaternion& q) | single-site-short1 call sites, 1 references; unused: - | {  		return 2.f * acosf(std::min(std::abs(q.w), 1.f));  	} |
| src/xrGame/ai/monsters/basemonster/base_monster_feel.cpp:523GetAngleCos = [&](const Fvector& v1, const Fvector& v2) | single-site-short1 call sites, 1 references; unused: - | {  					return v1.dotproduct(v2) / (v1.magnitude() * v2.magnitude());  				} |
| src/xrGame/ai/monsters/pseudogigant/pseudo_gigant.cpp:379GetAngleCos = [&](const Fvector& v1, const Fvector& v2) | single-site-short1 call sites, 1 references; unused: - | {  					return v1.dotproduct(v2) / (v1.magnitude() * v2.magnitude());  				} |
| src/xrGame/ai/monsters/telekinetic_object.cpp:252GetAngleCos = [&](const Fvector& v1, const Fvector& v2) | single-site-short1 call sites, 1 references; unused: - | {  					return v1.dotproduct(v2) / (v1.magnitude() * v2.magnitude());  				} |
| src/xrGame/problem_solver_inline.h:416DistanceNode = [this](const CState& Node1) | single-site-short1 call sites, 1 references; unused: - | {  		return estimate_edge_weight(Node1);  	} |
| src/xrGame/problem_solver_inline.h:411CalcCost = [this](const CState& Node1, const CState& Node2, const_iterator i) | single-site-short1 call sites, 1 references; unused: - | {  		return get_edge_weight(Node1, Node2, i);  	} |
| src/xrPhysics/Box3D/B3World.cpp:930Guard = [this]() | RAII scope cleanup - keep0 call sites, 0 references; unused: - | { SyncingCollision = false; } |
| src/xrPhysics/Box3D/B3World.cpp:319Complete = [this]() | RAII scope cleanup - keep0 call sites, 0 references; unused: - | { StaticGeometryTaskRunning.store(false, std::memory_order_release); } |
| src/xrPhysics/Box3D/B3World.cpp:240Guard = [this]() | RAII scope cleanup - keep0 call sites, 0 references; unused: - | { SyncingCollision = false; } |


<a id="loopaudit"></a>


## P2 — циклы и повторные операции

Смотрим не на количество while/for, а на работу, не зависящую от итерации, создание временных документов, повторное чтение, лишние копии, повторное вычисление границ и поиск. Выбранные модули src/xrGame,xrCore,xrEngine,xrUI,xrPhysics,xrServerEntities,xrNetServer,xrRHI,xrScripts; только C++ (Lua-файлы не трогать). AST частичный; не профилирование.

### Подтверждено: два XML-разбора на каждый контакт PDA

`UIPdaContactsWnd.cpp:137–167` UpdateInfo: RemoveAll, формирует m_pda_list, цикл :151–165 вызывает AddContact на каждый контакт. `:169–186` AddContact создаёт CUIPdaContactItem и вызывает Init. `UIPdaListItem.cpp:30–66` Init создаёт CUIXml, загружает pda_character.xml (:35–36); затем в :55 вызывает CUICharacterInfo::InitCharacterInfo по имени того же файла. `UICharacterInfo.cpp:130–135` эта перегрузка снова создаёт CUIXml и загружает тот же XML. Уже есть вариант `InitCharacterInfo(..., CUIXml*)` (:49).
`xrCore/FormatParsers/XML/xrXMLParser.cpp:162–272`: CXml::Load кэширует текст объединённого XML; при новом CXml даже cache hit вызывает m_Doc.Parse(cachedContent->c_str()) (:261). Только повторный Load того же объекта с тем же ключом возвращает без парсинга (:166). Поэтому при N контактах два Load и до 2N XML DOM-разборов/копий, плюс пересоздание всех виджетов при flNeedUpdate (не обязательно каждый кадр). Выносить layout одного файла перед циклом, использовать существующий overload с CUIXml*, проверить local root/cursor, отсутствие долгоживущих ссылок на XML, обновление кэша при смене UI-разрешения/аддонов. Виджеты уникальны и по-прежнему создаются на контакт; не превращать их в один объект. В отдельном месте UIGameLog.cpp:34–40 → UIPdaMsgListItem.cpp:14–38 новый XML на каждое сообщение, аналогично проверить переиспользование шаблона.

### Другие реальные кандидаты

**FontManager.cpp:20** — for(i < xml.GetNodesNum("",0,"mapping")) пересчитывает число узлов каждый проход. CXml::GetNodesNum (xrXMLParser.cpp:593–635) проходит sibling list: O(N) для подсчёта, затем вновь поиск i-го узла для чтения двух атрибутов. Можно вычислить count один раз или пройти sibling-узлами напрямую; небольшой стартовый конфиг, не кадровый hotpath.
**SkeletonMotions.cpp:58** — CInifile::Sect S = ini.r_section(buff) копирует секцию в цикле MAX_PARTS; далее только чтение S.Data. r_section возвращает ссылку (Xr_ini.cpp:973,981); использовать const-reference при неизменности INI в процессе. Не выносить сам r_section за цикл, секция меняется по i.
**LocatorAPI.cpp:1144** — for(i < strlen(N)), тело заменяет '/' на '\\' без изменения длины. Избавиться от повторного подсчёта длины либо проходить до NUL; компилятор может оптимизировать, но конкретно внутри блокировки m_files_lock работа не нужна. **Crypto_script.cpp:20** CRC64 так же вызывает strlen(input) в условии, вход не изменяется; оценить компиляцию без обещаний FPS. **xr_ioc_cmd.h:513**, console_commands.cpp:387,1481 — while с несколькими xr_strlen(S), удаляет последний ноль; длина действительно меняется, не кешировать неизменное число, можно двигать индекс.
**Контрпример:** xml_str_id_loader.h:159–167 создаёт CUIXml в цикле, но каждый проход загружает другой xml_file_full; документ может использоваться дальше для индекса. Это не повторение одного и того же разбора; проверить ownership/lifetime, не переносить Load за цикл. Аналогично xrXMLParser.cpp:218–228 загружает разные override-файлы.
64 registry lookup в циклах часто обращаются к разным ID; это корректно. Проверять только повторное разрешение одного ID/контекста, инварианты и lifetime. 168 AST new_expression в циклах не означают 168 утечек или бессмысленных аллокаций. Некоторые UI/сущности действительно создаются по одному объекту на итерацию.

**2865** for_range_loop
**35** xml/ini object
**5787** for_statement
**762** while_statement
**168** new_in_loop
**10** file/parse call
**3** xml/ini load
**13** allocation_call_in_loop
**10** condition recompute
**69** do_statement
**64** registry_lookup_in_loop
**64** lookup per iteration
**1** xml/ini new

Scanned 3903 files by selected module paths; 671 parsed loop-bearing files with partial AST. Lexical type detection includes pointers, references and nested types, not all allocations. Conditional expressions may be counted more than once where parser branches overlap; candidate list only.

### Candidate inventory

*Полная таблица (123 строк) находится в HTML-аудите; вручную разобранные примеры сохранены выше.*


<a id="lookup"></a>


### P1 — атакующий/защитник: подтверждённый регресс

relation_registry_actions.cpp:128, commit 171d1d316a (2025-07-31): git show непосредственно демонстрирует замену исходного net_Find(fight_data->attacker) на net_Find(fight_data->defender) при переходе от smart_cast к двум cast. База 2022 подтверждает правильное исходное поле. После проверки defender как CAI_Stalker условие attacking_stalker обычно всегда истинно, FIGHT_HELP_MONSTER потеряно. Устранять с сохранением исходных ролей, проверить null-ветку; исходники не менялись.
P2: game_sv_base.cpp:122–125 get_entity_from_eid(ALife::_OBJECT_ID) просто возвращает m_server->ID_to_entity(id); 64 строки с именем в xrGame, включая объявления. Старый GSC wrapper; пользователь предпочитает прямой ID_to_entity и удаление переходника после проверки callsites. Серверный CSE_Abstract не равен client CObject. Три Lua-адаптера: level.object_by_id и sim.net_find используют одинаковый cast_game_object, GetObjectByGameID smart_cast. Сохранить публичные имена и одну реализацию, не трогать Lua-скрипты.

### Ownership helpers

xrServer.cpp:3465–3489 TestObjectValidOnSvClient — equivalent predecessor is_object_valid_on_svclient in 2022 baseline. Checks client registry existence, CGameObject type, destroying/removed flags: different from server CSE lookup. Two separate parent/entity checks are meaningful, not duplicate-by-name. Review dependency on local registry and use of server state; preserve legitimate lifecycle restrictions.
xrServer.cpp:3492–3497 ReplaceOwnershipHeader — rewrites event code in packet at byte offset 6 via CopyMemory(...,2); old code already did this. GameObject.cpp:829–835 writes u16 M_EVENT, u32 timestamp, u16 event type, then destination ID; offset 6 is correct today, not a u16→u32 bug. Prefer central packet header operation with validated range and named field; no blind deletion. Single call at :3561 for forced ownership changes semantic event type.

### P2: _safe names and real invariants

xrServer.cpp:3335-3348 ent_name_safe is a legacy debug formatter, present in 2022; called only at :3359 in DEBUG. It resolves CSE by ID and returns an allocated xr_string, then Process_event_destroy immediately resolves the same ID again. Candidate: reuse one lookup and log the existing entity or NOTFOUND, keeping checks at the boundary. No get_name_safe found in this scan. Icon3dAdjust.cpp:46-49 safe_c_str(shared_str) returns c_str() or empty; 23 lexical references, including INI keys at :453-482 and diagnostic labels. shared_str::c_str() can be null; avoid masking missing required section by empty key, preserve optional text fallback. hide_indicators_safe (level_script.cpp:562) differs from hide_indicators: no HideShownDialogs, invokes OnExternalHideIndicators; public legacy API, not duplicate. normalize_safe and r_chunk_safe have necessary mathematical/file validation contracts, do not remove by suffix. Lexical names in selected modules: normalize_safe 279, safe_normalize 40, safe_c_str 23, r_chunk_safe 7, compare_safe 4 (includes comments), ent_name_safe 3, other safe variants 6. Counts are lexical lines and not defect counts.

## Object lookup / registry loops

AST scan of xrGame, xrPhysics, xrEngine, xrServerEntities. Candidate inventory, not automatic bugs.
**18** search wrapper candidates
**36** registry traversal candidates
**33** same net_Find expression groups

**Контракт:** CObjectList::net_Find(ALife::_OBJECT_ID) (xrEngine/xr_object_list.h:71–83) индексирует map_NETID, проверяя sentinel и границы (O(1)); CALifeObjectRegistry::object(id, no_assert) (alife_object_registry_inline.h:69–85) ищет ключ в map. ALife CSE и клиентский CObject не взаимозаменяемы: offline серверный объект может не иметь CObject.

#### P1 — реальная избыточность / возможная ошибка relation_registry_actions.cpp:121–133

```cpp
CObject* OD = Level().Objects.net_Find(fight_data->defender);
...
CObject* OA = Level().Objects.net_Find(fight_data->defender);
...
CAI_Stalker* attacking_stalker = GOA->cast_stalker();
```

FIGHT_DATA имеет разные attacker/defender (relation_registry.h:95–99); обе проверки здесь читают defender, поэтому при неизменном реестре attacking_stalker совпадает с defending_stalker. Проверить историю намерения и ветки FIGHT_HELP_HUMAN/MONSTER, не просто кэшировать указатель. Строки последней правки 171d1d316a (2025-07-31). Не доказана причина/автор исходного дефекта.

#### P1 — обход реестра по имени alife_simulator_script.cpp:212–225

```cpp
for (... it = self_->objects().objects().begin();
     it != self_->objects().objects().end(); ++it)
    if (xr_strcmp(it->second->name_replace(), name) == 0)
        return ...;
```

Вместо линейного O(N) поиска по name_replace уже есть CALifeObjectRegistry::object(const char*) с хеш-индексом (alife_object_registry_inline.h:104–125). Но индекс сначала требует P0 исправления 0xFFFF, проверки вместимости корзины, корректности обновления при переименовании и совпадения выбора для одинаковых имён. Только затем использовать его через существующий Lua-контекст. Commit de117758c3. Поиск по имени не заменяется net_Find без известного ID.

#### P2 — повторное использование поиска Три одинаковых адаптера Lua

- level_script.cpp:246–257, экспорт object_by_id на 1948.

- ScriptsSubsystems/CompatibilityBringeScripts.cpp:76–87, экспорт net_find на 95.

- game_cl_mp_script.cpp:60–68, экспорт GetObjectByGameID на 113.

Все ищут CObject по ID, приводят к CGameObject, возвращают lua_game_object либо null. Различается smart_cast/виртуальный cast; проверить контракт на допустимые типы и сохранить все публичные Lua-имена. Один существующий адаптер вместо трёх тел — не удаление API.

#### P2 — двойной линейный поиск в инвентаре Inventory.cpp:1501–1529

bfCheckForObject и get_object_by_id повторяют m_all → сравнение item->object().ID(). В src по каждому имени найдены только декларация и определение; первый virtual. Не удалять вслепую (ABI). Если требование именно принадлежность этому инвентарю, прямой net_Find сам по себе её не гарантирует; проверить m_pInventory и порядок регистрации либо свести к одному существующему поиску.

#### P2 — реальные повторные вызовы Map / DEBUG / PDA

- map_location.cpp:503,513 (CalcDirection) — тот же ID при двух отдельных вычислениях; 1086,1115,1146 и 1089,1124,1150 (Update) — повтор по объекту и игроку; обрабатывать отсутствие после cast, без хранения указателя надолго.

- GameObject.cpp:308–309 — одинаковый lookup сначала в I_ASSERT, затем в диагностике. Низкий эффект, не горячий путь успешного спавна.

- Legacy/object_handler_planner.cpp:118–119,169–170 — два одинаковых lookup в каждой функции форматирования. Сначала подтвердить живой legacy путь.

- PDA.cpp:216–222 и 261–264 — GetOriginalOwner/GetOwnerObject отдельно извлекают один и тот же ID; virtual, из src видны только объявления/определения. Кандидат на общий существующий путь после проверки внешнего ABI.

- Level.cpp:1332–1358 — два прохода по всему Level для debug vision/rays, можно объединить при обоих включённых флагах, не изменяя порядок, если он значим. Низкий приоритет, DEBUG.

#### P2 — горячий полный обход Actor.cpp:1755–1779

hovering_checker сканирует все объекты ради CClimableObject и дистанции до верхней точки. Проверка перед движением/геометрией (CheckFlyhack:2587); нет известного ID, а значит это не задача net_Find. Рассмотреть уже существующее пространственное/типовое множество при сохранении семантики; сначала профилировать. Проверка !who внутри цикла не защищает последующее разыменование who. Доступный вызов передаёт this. Commit db3691bdf6.

#### Обоснованные обходы / не считать slop Поиск по набору свойств, разные контексты

Viewer тесты ищут кандидатов по состоянию, имени, расстоянию и типу; RefreshNames (level_script.cpp:1213) обновляет клиентские предметы и offline имена ALife; Level_input.cpp:557 ищет позицию в порядке обхода, а не указатель по ID; Level.cpp:772 собирает статистику раз в секунду при включённой телеметрии, 1756 перезагружает настройки всех монстров; Level_network.cpp:299 экспортирует объекты. Переносить эти обходы в один net_Find нельзя. Для UICellItem.cpp:759/766 отдельные callback могут отработать в разные моменты, повторный lookup предотвращает использование устаревшего указателя. Повторы в разных switch/case и по переменной, переназначенной между поисками, не эквивалентны лишней работе.

### Search wrapper candidates

#### src/xrGame/ImUtils/Viewer/ViewerEditors.cpp:57 * CViewerOgfEditor::PreviewObject(CViewerSession& session) const

```cpp
{

		CObject* object = session.GetLevel() != nullptr ? session.GetLevel()->Objects.net_Find(PreviewId) : nullptr;

		return object != nullptr ? object->cast_game_object() : nullptr;

	}
```

### Registry traversal candidates (context included)

### Repeated net_Find (same expression; inspect branches, lifetime and reassignment)


*Развёрнутая инвентаризация кандидатов: см. соответствующую вкладку исходного HTML.*


<a id="interactionaudit"></a>


### Verified CHolderCustom owner cache

holder_custom.cpp:7-8 assigns m_owner = actor and m_ownerActor = actor->cast_actor(); :15-16 clears both. All direct field assignments found are attach/detach and constructor. The cached typed pointer is redundant state; consider Owner()/cast_actor() or typed accessor after inspecting lifetime and callers. Keep distinct network ownership and camera roles.

## Eat / ClientEat — car ownership — local HUD

### P1/P2: CInventory::Eat и ClientEat — разные контракты

`src/xrGame/Inventory.cpp:1535–1627, 1630–1671`: Eat применяет UseBy, обработчики, удаление; ClientEat повторяет шесть одинаковых предварительных проверок и только отправляет GEG_PLAYER_ITEM_EAT с ID. Сервер `xrServer.cpp:3252–3258` возвращает событие отправителю; `Actor_Events.cpp:229–287` обрабатывает его вызовом Eat. НЕ заменять ClientEat на Eat в клиентском вводе и не отправлять вновь сетевой пакет из обработчика события.
`ActorInput.cpp:349,1262`: два прямых вызова Eat под IsGameTypeSingle(). `:2918` выбирает Eat в SP, ClientEat в MP; это корректное разделение. `script_game_object.cpp:876–884` вызывает Eat без проверки режима; это было и в базе 2022, нуждается в проверке контекста MP, не доказан дефект. `UIActorMenuBase_events.cpp:158–174, 836` сам пакует тот же event, дополнительно переносит предмет из чужого инвентаря, поэтому нельзя слепо заменить ClientEat. Проверить порядок transfer→eat, ownership, число списаний, подтверждение и эффекты. Общую валидацию вынести только если контракты сохраняются. Оба метода H_Parent()->ID() без проверки H_Parent на null, при несогласованном состоянии возможен сбой. `eatable_item.cpp:140–` UseBy применяет влияние/boosters, изменение числа использований и зависит от режима/аниматора. Не трогать Lua-скрипты.

### P2: IsLocalDriver — водитель не равен локальной камере

`CarCameras.cpp:167–184, 209,259`: IsLocalDriver(Driver) проверяет Driver != nullptr и (Driver == g_actor || Driver->IsMyCamera()). `Car.cpp:2148–2149,2168–2169` и CarCameras.cpp:180 дублируют null-проверку. `holder_custom.h:13–25` уже содержит m_owner и m_ownerActor, Owner()/OwnerActor(). Car.cpp:3411–3437 привязывает holder и seat; :3345–3356 detach; :990 получает m_net_owner из CSE; :2009 сохраняет Owner. FreeMP/game_sv_freemp.cpp:534–570 обрабатывает GAME_EVENT_MP_CAR_SEAT, валидирует ActorID и владельца, передаёт ApplyReportedSeat. То есть предложенная репликация идентификатора владельца уже частично есть.
H_Parent — иерархия предмета, не гарантированный водитель. OwnerActor — кандидат на единый локальный доступ; m_net_owner/CSE Owner — сетевое владение; IsMyCamera — текущая наблюдаемая сущность (xr_object.cpp:66), isLocalPlayer — CurrentControlEntity (:71). Эти роли нельзя слить одной проверкой. Уточнить, почему g_actor ИЛИ камера, когда нужно только представление от первого лица; пассажир, наблюдатель и удалённый водитель не должны скрываться из-за чужого HUD. Упростить повторные проверки после тестов камеры/seat/MP.

### P1/P2: g_player_hud вызывается по типу родителя, а не по локальному виду

`HudItem.cpp:362–366` вызывает UpdateMovementLayers при H_Parent()->cast_actor(), без проверки локальной камеры или прикрепления к HUD; другая CActor (MP) проходит, обычный stalker NPC — нет. ParentIsActor() эквивалентен типовой проверке, не исправляет локальность. В :653 и :1418 уже проверяются g_player_hud, HudItemData и attached_item(0), CameraRig. `Weapon.cpp:4104,4167` вызывает UpdateMovementLayers под HudItemData != nullptr — проверить, включает ли это только локальный HUD и кто владеет данными. Имен nearwall/near_wall в текущем src не найдено; не утверждать, что эта конкретная функция обновляется для всех NPC. Проверить фактический путь HUD/камеры и физического визуала, не отключать общую анимацию NPC.

### P2: CWeapon UpdatePosition / UpdatePosition_alt

Weapon.cpp:2639-2670: same logic, except m_StrapOffset vs m_StrapOffsetAlt; alt virtual in Weapon.h:774, calls at Weapon.cpp:108,194. Preserve both real call paths and offset selection; one shared implementation after checking overrides. Alt introduced 33fd7588ef (2026-05-31), ordinary UpdatePosition present in 2022 baseline.
Weapon.cpp:2502-2515: Found && Sight != this && Sight == m_sights[m_sight_idx] && (!bScopeIsHasTexture || Allow3DScopes() || IsCollimatorInstalled()). Long condition is not proof of AI; check invariant of index, Item validity and each predicate before simplifying. Last change 864fc09c3b (2026-12-08).

### P3: five one-statement PDM setters

Weapon.cpp:3039-3063, Weapon.h:978-987. Set_PDM_Base/Vel_F/Accel_F/Crouch/Crouch_NA each assign a different field in SPDM m_pdm. All five setter call sites are editor/debug controls in ImUtils/WeaponManager.cpp:1494-1526; not present in baseline, blame 96372811b2 (2024-11-23). Getters are virtual and also used in normal game code; not equivalent to setters. Candidate to review editor-only property editing boundary and API surface; not dead methods, do not remove without preserving editor controls. Five short methods alone do not prove slop.


<a id="manual"></a>


## Подтверждённые примеры

**P0 — самый высокий приоритет: завершить миграцию ID u16 → u32 и проверить сетевой формат, sentinel, реестры. Пока только аудит.**

## Проверенные точки для обсуждения

Не применять автоматически. Каждая правка — после подтверждения пользователя и функциональной проверки.

#### Высокий приоритет **Actor: несколько источников состояния** — src/xrGame/Actor_Network.cpp:65–79, 494–568, 829–835; src/xrEngine/LevelServices.h:13; src/xrGame/ImUtils/Viewer/ViewerSession.cpp:716–720; src/xrGame/game_sv_mp.cpp:609

g_actor, g_actor_single, GActorInterface и Level().Services.Actor одновременно поддерживаются при спавне и Viewer. Services.Actor добавлен de117758c (wh1t3lord, 2026-11-27) для параллельных Level Viewer. Симулация нужна, но не все её подсистемы нуждаются в локальном актёре; аудит вызовов Actor() в контексте Viewer необходим. net_Destroy явно очищает g_actor и Services.Actor, не g_actor_single, а RespawnPlayer разыменовывает последний. Возможное устаревание указателя, не доказанное падение.
**Предложение:** Разделить текущий уровень/контролируемую сущность и основного игрока. Единая точка доступа к актёру, определить явные требования симуляции; не удалять отдельные роли без проверок сетевого режима и Viewer.

#### Доказанный дубль **Actor: переходник и хардкод аптечек** — src/xrGame/Actor.cpp:69–85, 1459; src/xrGame/medkit.h:12

IsActorHelpWoundedMedkitSection(section) единственной строкой возвращает IsMedkitSection(section); один вызов в TryRegisterHelpWounded. Реальная проверка жёстко сравнивает три секции medkit / medkit_army / medkit_scientific. CMedkit уже существует.
**Предложение:** После проверки семантики пользовательских секций использовать тип CMedkit или явную возможность предмета. Переходник не даёт собственной логики; не удалять проверку состояния NPC как таковую.

#### Стиль / низкий риск **Одиночная constexpr в namespace** — src/xrGame/Actor.cpp:103–108, 3011

maxActorStatDistanceStepMeters — одна constexpr float в безымянном namespace и единственное использование. Для namespace-scope constexpr внутренняя линковка уже обычно обеспечена const, поэтому оболочка здесь не добавляет полезной изоляции.
**Предложение:** Сохранить именованную константу; удалить только избыточную оболочку после проверки соседних деклараций.

#### Доказанный дубль **Машины: два одинаковых enum** — src/xrGame/Vehicles/Car/Car.h:538–545; CarDriverLegs.h:16–21; Car.cpp:102–114, 2155, 2188

EDriverFirstPersonLegs и EMode одинаковы (Auto/None/On). ToDriverLegsMode конвертирует их через switch. Car.h уже включает CarDriverLegs.h. Декларация переходника введена c241925e.
**Предложение:** Один enum, без переходника; проверить сохранённые значения и Lua/конфиг.

#### Доказанный дубль **IK рук: инициализация повторяется** — src/xrGame/Vehicles/Car/CarDriverHands.cpp:1556–1567 и 1730–1741

Одинаковый сброс девяти полей массива для двух рук в BuildAnatomicalCalibration и Destroy; обе копии из 1857092b.
**Предложение:** Общий ResetAnatomicalCalibration или единая структура состояния; снимать только дубли, не менять IK.

#### Архитектура / обсудить **Выбор OMF по версии серверной сущности** — src/xrGame/Vehicles/Car/Car.cpp:96–100, 4160

IsSocGame определяет SoC через current_server_entity_version == 7 исключительно для выбора driver_car_animation_soc. Это смешение версии серверного формата с визуальной конфигурацией.
**Предложение:** Сделать имя OMF явным в конфиге соответствующей игры. До удаления проверить старые конфиги и совместимость.

#### Кандидат на удаление **Actor: ConvState без вызовов** — src/xrGame/Actor_Network.cpp:83–100; src/xrGame/Actor.h:823

Поиск по всему дереву: только объявление и определение, ни одного текстового вызова. Функция была ещё в базовом снимке 75086d14 (2022); поздний blame от переноса/изменения не делает её новым кодом. Несколько независимых if корректны для битовых флагов, switch не эквивалентен.
**Предложение:** проверить экспорт/внешний API и условные конфигурации, затем удалить если реально не используется. Если используется — группировать пары флаг/строка таблицей, без изменения порядка.


<a id="state"></a>


## Глобальные указатели и привязки к секциям

Список похожих глобальных имён одного типа по суффиксу, лексический поиск. Это не доказательство, что роли одинаковы. Пример g_actor вынесен в проверенные точки. Проверки section-name — совпадения строк с прямым сравнением, могут включать легитимную логику.

### Строковые сравнения секций (включая старый код)


*Развёрнутая инвентаризация кандидатов: см. соответствующую вкладку исходного HTML.*


<a id="ownership"></a>


## Локальный актёр, принадлежность и authority

Это разные вопросы: является ли объект CActor, чей он, активный ли локальный игрок, кто имеет сетевую авторитетность. Сбор по именам и характерным выражениям; одинаковые имена/текст не гарантируют одинаковую семантику.

**221** проверок и объявлений
**2** одинаковых выражений с разными именами
**55** локальных функций без других текстовых ссылок

### Точные повторения выражений при разных именах

Смысл владельца/актора может различаться с контекстом, поэтому проверять места вызова.

#### Одинаковая запись `H_Parent()&&H_Parent()->cast_actor()` · 2 мест

- ParentMayHaveAimBullet · src/xrGame/Weapon.cpp:4900

- ParentIsActor · src/xrGame/Weapon.cpp:4905

#### Одинаковая запись `ParentIsActor()` · 2 мест

- IsActor · src/xrGame/WeaponMagazined.cpp:637

- parent_actor · src/xrGame/WeaponMagazined.cpp:1756

### Локальные функции без других текстовых упоминаний

55 кандидатов — полный список в HTML, не считать отсутствие текстовой ссылки доказательством недостижимости.


*Развёрнутая инвентаризация кандидатов: см. соответствующую вкладку исходного HTML.*


<a id="netapi"></a>


## Сетевые условия и оригинальные API владельца

**6 прямых + 1 смешанная** комбинаций сетевых условий
**118** мест H_Parent + cast

#### src/xrGame/Level.cpp:1679–1693 · Level.h:689–690

```cpp
OnServer() = Level().IsServer()
IsServer() = Server != nullptr && !IsDemoPlayStarted()
OnClient() = Level().IsClient()
IsClient() = IsDemoPlayStarted() || Server == nullptr
```

При одном Level OnServer и OnClient взаимно дополнительные. OnServer && Server избыточно, OnClient && Server означает демо при существующем Server, а не всегда false. Но bare Server в CLevel::методе и глобальный Level() могут относиться к разным уровням в Viewer. Не упрощать, пока это не доказано.
Level_network.cpp:338,370; Level_start.cpp:372; console_commands_mp.cpp:1458 имеют аналогичные комбинации ещё в снимке 2022-го. Это не новый AI-код сам по себе.

#### Оригинальные функции: ParentIsActor, GetHUDmode

ParentIsActor() (ShootingObject.h:67, Weapon.cpp:4905) и ParentMayHaveAimBullet() уже существовали в базе 2022; тело одинаково сейчас. Сохранять виртуальные контракты, при необходимости делегировать проверку. Точное GetHudOwner(), IsHudOwner(), IsActorOwner(), IsHudParentActor() не найдено в текущем дереве IX-Ray; не следует переносить названия другой ветки без проверки.
GetHUDmode() (HudItem.cpp:991) проверяет m_object, H_Parent, cast_actor и HUDview; GetHUDSoundMode() дополнительно HudItemData, но только при наличии объекта/родителя. Это не простой IsActor и не равнозначно получению указателя. 94/27 однострочных упоминаний по первому grep — только ориентир; список ниже содержит дополнительные формы и контекст.

#### src/xrGame/Actor_Network.cpp:516 · смешанная комбинация ролей

```cpp
OnClient() || (OnServer() && !g_dedicated_server)
```

При одном глобальном Level OnClient и OnServer — дополнения. Формально эквивалентно OnClient() || !g_dedicated_server. Но исходная запись может лучше выражать намерение «клиент либо недедицированный сервер». Это не ошибка; оставить до согласования стиля.

### Boolean guards с OnServer/OnClient и Server

#### Режим демо + Server src/xrGame/EditorLevel.cpp:188 — OnClient(); Server · Смешанный контекст global Level()/this — не упрощать без доказательства · не найдено в базе буквально

```cpp
OnClient() && Server
```

Условная таблица при одном Level, порядок (Server, Demo): 00, 01, 10, 11 → 0001. Для дополнительных операндов таблица относится только к указанным сетевым атомам.
Кандидаты избыточности: нет доказанного лишнего атома

#### Избыточный операнд при одном Level src/xrGame/Level_network.cpp:338 — Server; OnServer() · Смешанный контекст global Level()/this — не упрощать без доказательства · Другие операнды 1 · выражение присутствует в базе 2022

```cpp
Server && game_configured && OnServer()
```

Условная таблица при одном Level, порядок (Server, Demo): 00, 01, 10, 11 → 0010. Для дополнительных операндов таблица относится только к указанным сетевым атомам.
Кандидаты избыточности: Server

#### Избыточный операнд при одном Level src/xrGame/Level_network.cpp:370 — Server; OnServer() · Смешанный контекст global Level()/this — не упрощать без доказательства · выражение присутствует в базе 2022

```cpp
Server && OnServer()
```

Условная таблица при одном Level, порядок (Server, Demo): 00, 01, 10, 11 → 0010. Для дополнительных операндов таблица относится только к указанным сетевым атомам.
Кандидаты избыточности: Server

#### Режим демо + Server src/xrGame/Level_start.cpp:372 — OnClient(); Server · Смешанный контекст global Level()/this — не упрощать без доказательства · выражение присутствует в базе 2022

```cpp
OnClient() && Server
```

Условная таблица при одном Level, порядок (Server, Demo): 00, 01, 10, 11 → 0001. Для дополнительных операндов таблица относится только к указанным сетевым атомам.
Кандидаты избыточности: нет доказанного лишнего атома

#### Избыточный операнд при одном Level src/xrGame/Vehicles/Car/CarDoors.cpp:3646 — OnServer(); Level().Server!=nullptr · не найдено в базе буквально

```cpp
OnServer() && Level().Server != nullptr
```

Условная таблица при одном Level, порядок (Server, Demo): 00, 01, 10, 11 → 0010. Для дополнительных операндов таблица относится только к указанным сетевым атомам.
Кандидаты избыточности: Level().Server!=nullptr

#### Избыточный операнд при одном Level src/xrGame/console_commands_mp.cpp:1458 — Level().Server; OnServer() · Другие операнды 2 · выражение присутствует в базе 2022

```cpp
g_pGameLevel && Level().Server && OnServer() && Level().Server->game
```

Условная таблица при одном Level, порядок (Server, Demo): 00, 01, 10, 11 → 0010. Для дополнительных операндов таблица относится только к указанным сетевым атомам.
Кандидаты избыточности: Level().Server

### Места получения/проверки родителя

Тип: {'InventoryOwner': 27, 'CActor': 91}. Получение указателя нельзя заменить bool-проверкой. Список лексический, не является списком автоматических замен.

*Полная таблица (118 строк) находится в HTML-аудите; вручную разобранные примеры сохранены выше.*


<a id="casts"></a>


## Повторные getter/cast и null-проверки

**197** условий-кандидатов
**26** пар CInventoryOwner / CActor
**0** проверок this на null

#### Что проверять перед упрощением

H_Parent() — inline getter Parent (xr_object.h:178–179); повторные обращения в одном выражении можно рассмотреть как кандидаты на локальный указатель. Прямой cast_actor() проверяет сам объект, а H_Parent()->cast_actor() — родителя. H_Parent() != nullptr && H_Parent()->cast_actor() == nullptr не эквивалентно !ParentIsActor(): последнее обычно true и для объекта без родителя. Не удалять guard на nullptr вслепую.
CActor наследует CInventoryOwner (Actor.h:93–97). Если нужен исключительно CActor, последовательный тест типа InventoryOwner может быть лишним; когда разные ветки поддерживают NPC-инвентарь, обе роли осмысленны. Касты одного исходного объекта в разных ветках не доказательство дубля.
Проверка this на nullptr внутри обычного метода не спасает вызов через нулевой указатель по стандартному C++. По найденным условиям таких проверок 0. Это только текущее дерево, не утверждение о других форках.

### Касты CInventoryOwner и CActor одного источника / друг за другом

Совпадение в рамках функции — основание для просмотра всего контекста, не автоматическая замена.

#### Два каста одного источника src/xrGame/Actor.cpp:2114 / 2043 — CActor::UpdateCL() · источник pEntityAlive

```cpp
pEntityAlive->cast_inventory_owner()
pEntityAlive->cast_actor()
```

#### Два каста одного источника src/xrGame/Actor.cpp:2114 / 2078 — CActor::UpdateCL() · источник pEntityAlive

```cpp
pEntityAlive->cast_inventory_owner()
pEntityAlive->cast_actor()
```

#### Два каста одного источника src/xrGame/Flamethrower.cpp:448 / 444 — CFlamethrower::OnStateSwitch(u8 S) · источник H_Parent()

```cpp
H_Parent()->cast_inventory_owner()
H_Parent()->cast_actor()
```

#### Два каста одного источника src/xrGame/Flamethrower.cpp:449 / 444 — CFlamethrower::OnStateSwitch(u8 S) · источник H_Parent()

```cpp
H_Parent()->cast_inventory_owner()
H_Parent()->cast_actor()
```

#### Два каста одного источника src/xrGame/Flamethrower.cpp:453 / 444 — CFlamethrower::OnStateSwitch(u8 S) · источник H_Parent()

```cpp
H_Parent()->cast_inventory_owner()
H_Parent()->cast_actor()
```

#### Два каста одного источника src/xrGame/Flamethrower.cpp:454 / 444 — CFlamethrower::OnStateSwitch(u8 S) · источник H_Parent()

```cpp
H_Parent()->cast_inventory_owner()
H_Parent()->cast_actor()
```

#### Два каста одного источника src/xrGame/Flamethrower.cpp:458 / 444 — CFlamethrower::OnStateSwitch(u8 S) · источник H_Parent()

```cpp
H_Parent()->cast_inventory_owner()
H_Parent()->cast_actor()
```

#### Два каста одного источника src/xrGame/Flamethrower.cpp:459 / 444 — CFlamethrower::OnStateSwitch(u8 S) · источник H_Parent()

```cpp
H_Parent()->cast_inventory_owner()
H_Parent()->cast_actor()
```

#### Два каста одного источника src/xrGame/FreeMP/game_sv_freemp_trade.cpp:26 / 20 — game_sv_freemp::OnPlayerTrade(NET_Packet& P, ClientID const& clientID) · источник finded_object

```cpp
finded_object->cast_inventory_owner()
finded_object->cast_actor()
```

#### Два каста одного источника src/xrGame/LevelInspector.cpp:3676 / 3666 — LevelInspector::DrawObjects() · источник GO

```cpp
smart_cast<CInventoryOwner*>(GO)
GO->cast_actor()
```

#### Два каста одного источника src/xrGame/Missile.cpp:618 / 637 — CMissile::UpdateXForm() · источник GO

```cpp
GO->cast_inventory_owner()
GO->cast_actor()
```

#### Два каста одного источника src/xrGame/Weapon.cpp:113 / 170 — CWeapon::UpdateXForm() · источник go

```cpp
go->cast_inventory_owner()
go->cast_actor()
```

#### Два каста одного источника src/xrGame/WeaponMagazined.cpp:1265 / 1236 — CWeaponMagazined::OnStateSwitch	(u8 S) · источник H_Parent()

```cpp
H_Parent()->cast_inventory_owner()
H_Parent()->cast_actor()
```

#### Два каста одного источника src/xrGame/WeaponMagazined.cpp:1266 / 1236 — CWeaponMagazined::OnStateSwitch	(u8 S) · источник H_Parent()

```cpp
H_Parent()->cast_inventory_owner()
H_Parent()->cast_actor()
```

#### Два каста одного источника src/xrGame/WeaponMagazined.cpp:1270 / 1236 — CWeaponMagazined::OnStateSwitch	(u8 S) · источник H_Parent()

```cpp
H_Parent()->cast_inventory_owner()
H_Parent()->cast_actor()
```

#### Два каста одного источника src/xrGame/WeaponMagazined.cpp:1271 / 1236 — CWeaponMagazined::OnStateSwitch	(u8 S) · источник H_Parent()

```cpp
H_Parent()->cast_inventory_owner()
H_Parent()->cast_actor()
```

#### Два каста одного источника src/xrGame/WeaponMagazined.cpp:1280 / 1236 — CWeaponMagazined::OnStateSwitch	(u8 S) · источник H_Parent()

```cpp
H_Parent()->cast_inventory_owner()
H_Parent()->cast_actor()
```

#### Два каста одного источника src/xrGame/WeaponMagazined.cpp:1281 / 1236 — CWeaponMagazined::OnStateSwitch	(u8 S) · источник H_Parent()

```cpp
H_Parent()->cast_inventory_owner()
H_Parent()->cast_actor()
```

#### Два каста одного источника src/xrGame/ai/monsters/basemonster/base_monster_feel.cpp:124 / 58 — CBaseMonster::GetDistanceSoundRange(int Type, CObject* Source) const · источник Owner

```cpp
smart_cast<CInventoryOwner*>(Owner)
Owner->cast_actor()
```

#### Два каста одного источника src/xrGame/map_location.cpp:1087 / 1126 — CRelationMapLocation::Update() · источник finded_object

```cpp
finded_object->cast_inventory_owner()
finded_object->cast_actor()
```

#### Два каста одного источника src/xrGame/map_location.cpp:1087 / 1151 — CRelationMapLocation::Update() · источник finded_object

```cpp
finded_object->cast_inventory_owner()
finded_object->cast_actor()
```

#### Два каста одного источника src/xrGame/map_location.cpp:1090 / 1126 — CRelationMapLocation::Update() · источник finded_object

```cpp
finded_object->cast_inventory_owner()
finded_object->cast_actor()
```

#### Два каста одного источника src/xrGame/map_location.cpp:1090 / 1151 — CRelationMapLocation::Update() · источник finded_object

```cpp
finded_object->cast_inventory_owner()
finded_object->cast_actor()
```

#### Два каста одного источника src/xrGame/relation_registry_actions.cpp:87 / 86 — RELATION_REGISTRY::Action (CEntityAlive* from, CEntityAlive* to, ERelationAction action) · источник from

```cpp
from->cast_inventory_owner()
from->cast_actor()
```

#### Два каста одного источника src/xrGame/trade2.cpp:121 / 105 — CTrade::TransferItem(CInventoryItem* pItem, bool bBuying, bool bFree) · источник O2

```cpp
O2->cast_inventory_owner()
O2->cast_actor()
```

#### Два каста одного источника src/xrGame/ui/UITalkWnd.cpp:236 / 236 — CUITalkWnd::ValidateTalkContext() const · источник actorObject

```cpp
actorObject->cast_inventory_owner()
actorObject->cast_actor()
```

#### Ручная проверка 26 пар Два типа одного исходного указателя

Речь о smart_cast<CActor*>(result) и smart_cast<CInventoryOwner*>(result), не вложенных кастах. Среди 26 пар (12 функций) точной пары двух smart_cast с одинаковым аргументом не обнаружено; есть виртуальные аналоги и смешанные вызовы. Разбор:

- **UITalkWnd.cpp:71,230–237 (1) — сильный кандидат.** m_pOurInvOwner получен из m_pActor; CActor наследует CInventoryOwner, Actor.h:136 возвращает this. Две проверки идентичности actorObject избыточны при инварианте связи полей. Commit de117758c3.

- **Actor.cpp:2039–2114 (2) — повтор cast_actor.** IsPlayerPtr вычислен на 2043; 2078 повторяет проверку того же объекта в else после проверки IsPlayerPtr. InventoryOwner нужен отдельно для NPC.

- **map_location.cpp:1086–1151 (4) — повтор поиска.** На 1086/1089 разные ID в одной переменной. Поиски m_pInvOwnerActorID (1089,1124,1150) повторяются; на 1126/1151 результат cast_actor без проверки разыменовывается. Не отождествлять m_objectID и игрока. Commit 496771097c.

- **FreeMP/game_sv_freemp_trade.cpp:18–26 (1) — ложное совпадение.** Разные ID игрока и торговца.

- **trade2.cpp:99–121 (1) — разные ветки.** O2 меняется через swap и имеет разные роли.

- **Flamethrower.cpp:444–459, WeaponMagazined.cpp:1236–1281 (12) — независимые case.** Актор и InventoryOwner нужны в разных ветках. Проверить повтор getter внутри case отдельно.

- **Weapon.cpp:113/170, Missile.cpp:618/637 (2) — разные возможности.** InventoryOwner для прикрепления игрового предмета, Actor для представления анимации. Сохранить NPC.

- **LevelInspector.cpp:3666/3676 (1) — разные роли.** Сравнение с локальным игроком и отображение инвентаря NPC.

- **base_monster_feel.cpp:58/124 (1) — разные ветки.** Actor для состояния движения; InventoryOwner может быть NPC.

- **relation_registry_actions.cpp:86–93 (1) — разные роли.** Actor для действий игрока, InventoryOwner также для отношений NPC.

Не удалять каждый второй cast автоматически. Исходники не изменены.

#### Роль уровня и dedicated Actor_Network.cpp:516

AST-проверка if/while/тернарных условий C++ файлов src (без src/3rd-party) выявила одно условие с OnClient/OnServer или IsClient/IsServer и g_dedicated_server:

```cpp
OnClient() || (OnServer() && !g_dedicated_server)
```

Level.cpp:1679–1693: OnClient и OnServer одного уровня взаимодополняющие. Формула равносильна OnClient() || !g_dedicated_server, но не тождественна !g_dedicated_server при OnClient()==true и dedicated==true. Флаг процесса задаётся в xrDedicatedServer.cpp:35 и xrServerCLI/xrDedicatedServer.cpp:132. Блок назначает локального MP-актора в g_actor/GActorInterface и отправляет FreeMP spawn event. Если контракт — только процессы игрока (включая listen server), !g_dedicated_server лучше выражает цель; проверить выделенный сервер и переходный/демо-контекст перед заменой. Commit 7466e8c09c (Himeko5170, 2026-11-09).


*Развёрнутая инвентаризация кандидатов: см. соответствующую вкладку исходного HTML.*


<a id="copyexact"></a>


## Копирование shared_str для чтения

Владение shared_str уже удерживает interned данные; const shared_str& только для стабильного живого объекта, результат по значению можно оставить shared_str. Не хранить c_str временного объекта за пределами полного выражения; учитывать nullptr и изменение/освобождение исходника.

### P2: проверенные лишние преобразования

| Место | Что происходит | Предложение |
| --- | --- | --- |
| src/xrGame/ui/UIPdaWnd.cpp:197–203 | translate возвращает shared_str → xr_string → shared_str; проверка empty. | Оставить shared_str и проверить size, сохранить пустую строку при необходимости. |
| src/xrGame/ui/UIActiveTaskCard.cpp:217–233 | translate → xr_string Label, только c_str при форматировании. | shared_str Label, сохранить ветку пустой строки. |
| src/xrGame/ui/UITaskJournalWnd.cpp:1155–1204 | ParseStringFromScript возвращает shared_str; TitleText и DescriptionText копируются для SetText/AddDetailsText. | Оставить shared_str, проверить lifetime и пустые значения. |
| src/xrGame/AnomalyGravity.cpp:244–247 | cNameSect → xr_string → strcmp (уже отмечено). | cNameSect_str() или один раз интернировать список секций. |
| src/Editors/LevelEditor/Editor/Entry/Particles/EParticlesObject.cpp:180,226,283–302 | Копия m_RefName нужна, потому что Compile очищает m_RefName при неудаче. | Не убирать сохранение имени; shared_str Copy = m_RefName удержит старое значение без копии байтов. |
| src/xrGame/ui/UIPdaWnd.cpp:178–181 | Копия используется для конкатенации даты и времени. | Не считать ненужной. |

STRING_ID/STRING_VALUE в string_table.h:6–7 = shared_str; CObject::cNameSect() возвращает shared_str по значению, cNameSect_str() предоставляет const char* без такого преобразования (xr_object.h:283–284). В заголовках и вызовах проверяем исходный тип, а не просто наличие .c_str().

### Additional API-based candidates (12)

Lexical initialization from translation/section/INI/time with c_str use nearby. Includes justified modification, concatenation, and ownership cases; inspect each function.

| Location | Initialization |
| --- | --- |
| src/xrGame/AnomalyGravity.cpp:244 | xr_string obj_section = obj->cNameSect().c_str(); |
| src/xrGame/EncyclopediaCatalog.cpp:697 | const xr_string Key = xr_string(EncyclopediaCatalogConfig::ItemKey) + Item->object().cNameSect().c_str(); |
| src/xrGame/ImUtils/WeaponCustomize.cpp:396 | const xr_string Name = BuildName[0] ? BuildName : xr_string(weapon->object().cNameSect_str()).append("_build"); |
| src/xrGame/ui/UIActiveTaskCard.cpp:217 | const xr_string Label = LabelId.size() ? g_pStringTable->translate(LabelId).c_str() : ""; |
| src/xrGame/ui/UIActiveTaskCard.cpp:346 | xr_string Result = LevelName.size() ? g_pStringTable->translate(LevelName).c_str() : ""; |
| src/xrGame/ui/UIKeyBinding.cpp:62 | xr_string caption = g_pStringTable->translate(captionId).c_str(); |
| src/xrGame/ui/UIMapInfo.cpp:75 | xr_string S = g_pStringTable->translate(map_name).c_str(); |
| src/xrGame/ui/UIPdaWnd.cpp:178 | xr_string gameDateTime = *InventoryUtilities::GetGameTimeAsString(InventoryUtilities::etpTimeToMinutes); |
| src/xrGame/ui/UIPdaWnd.cpp:197 | const xr_string translatedLevel = *g_pStringTable->translate(levelId.c_str()); |
| src/xrGame/ui/UIPersonalSpotsWnd.cpp:426 | xr_string Result = LevelName.size() ? g_pStringTable->translate(LevelName).c_str() : ""; |
| src/xrGame/ui/UITaskJournalWnd.cpp:1155 | const xr_string TitleText = g_pStringTable->ParseStringFromScript(Task->m_Title).c_str(); |
| src/xrGame/ui/UITaskJournalWnd.cpp:1156 | const xr_string DescriptionText = Task->m_Description.size() ? g_pStringTable->ParseStringFromScript(Task->m_Description).c_str() : ""; |


<a id="inlineaudit"></a>


## P3 — структура _inline.h и небольших единиц трансляции

Задача по согласованию: объединять мелкие нешаблонные inline-реализации с декларациями в .h, крупные нешаблонные реализации переносить в соответствующий .cpp только после проверки используемости, экспортов DLL и производительности. Не переносить шаблоны из заголовков; не дублировать реализации. IC = inline (xrCore.h:14); ICF — forceinline/always_inline на соответствующих платформах, не бездумно убирать. Определение метода в теле класса неявно inline. _inline.h — соглашение об организации, не оптимизация само по себе.

**344** inline-файла по имени
**50** маленькие кандидаты
**166** с шаблонами — оставить определения видимыми
**13** крупные нешаблонные кандидаты на разделение
**115** ручная проверка

Критерии маленьких: существующий соседний заголовок, единственный обнаруженный include из него, не более 40 строк кода и 5 AST-функций, тела не более 24 токенов, нет template/ICF/дополнительных include/условной компиляции/ошибок парсера. Это консервативный список, не автоматическое удаление. 137 файлов имеют partial AST (не равно ошибка компиляции). Учтены src, без 3rd-party; поиск includes по имени и относительным путям может не видеть макросы и косвенные включения. Не все inline-файлы обязаны исчезнуть.

### Примеры

**src/xrScripts/script_thread_inline.h** — 29 строк, 4 геттера active/script_name/thread_reference/lua; включён только из script_thread.h:41. Перенести тела в класс CScriptThread, сохранить типы возврата и const, проверить экспорт и удалить только ставший лишним include после проверки сборки. Не менять script_name на const shared_str& без проверки времени жизни и ABI. Аналогичные файлы script_process_inline.h, script_storage_inline.h.

**src/xrEngine/AI/game_graph_inline.h** — 315 строк, 43 нешаблонных определения. Короткие header(), accessible(), valid_vertex_id(), vertex(), value(), edge_weight() и компактные accessor-ы CVertex/CEdge оставить inline в соответствующих классах (game_graph.h/game_graph_space.h). Сериализация SLevel::load/save (244,253), CHeader::load/save (262,280) — кандидаты для существующего xrEngine/AI/game_graph.cpp; до перемещения проверить, что GameGraph::SLevel/CHeader не размечены отдельным ENGINE_API и используются из других DLL/инструментов. Проверить линковку всех потребителей, при необходимости экспорт. distance(), mask(), begin() участвуют в поиске пути; не переносить в cpp только из-за размера, проверить hotpath. Две перегрузки mask :17,25 имеют идентичный алгоритм, разные параметры; рассмотреть общий внутренний алгоритм без удаления публичных сигнатур.

**src/xrServerEntities/xrServer_Space.cpp** — 6 строк, один operator<<(ISaveObject&, SRotation&) последовательно пишет yaw, pitch, roll. Можно рядом с подходящей серверной реализацией, но файл явно включён src/utils/xrLevelBuilder/CMakeLists.txt:46, поэтому предварительно проверяем все цели сборки; не удалять его механически.

**Порядок:** 1) маленькие безопасные заголовки по одному модулю; 2) убрать только ненужные include и записи CMake, не менять внешние API; 3) крупные файлы разделить на горячие getters и холодные функции; 4) шаблоны оставить в заголовках/inline.h; 5) отдельная компиляция Debug/Release, editor/SDK/build tools, проверка ODR, экспортов, упаковки/сериализации. Это задача после P0/P1, исходники не менялись.

### P3 — пустые файлы и разнесённые constructor/destructor

Пустые и guard/pragma-only файлы — отдельный список. Например, script_ini_file_inline.h действительно содержит только комментарии и #pragma once; включён script_ini_file.h:70. script_stack_tracker_inline.h включён script_stack_tracker.h:32; stalker_danger_planner_inline.h и stalker_property_evaluators_inline.h тоже пустые. Удалять их можно только после удаления всех include и проверки build manifests. Не трогать сторонние библиотеки без необходимости.
Другая категория — .cpp, где только include или #pragma hdrstop. Даже такой файл может быть PCH translation unit, явной инстанциацией через заголовок или требоваться проектной конфигурацией. Не приравнивать к пустым.
По нешаблонным _inline.h обнаружено 72 лексические пары специальных методов с противоположным методом в .cpp, в том числе 70 в той же директории (две cross-directory совпадения имени не считать подтверждёнными). В узком проходе все найденные пары — inline-конструктор + деструктор в cpp, не наоборот. Например CALifeSurgeManager (_inline.h:11, .cpp:27) и CALifeStorageManager (_inline.h:11, .cpp:39): короткие конструкторы с инициализацией, пустые деструкторы. Можно объединить объявления/реализации с проверкой vtable/key function, неполных типов и DLL. Пустой virtual destructor не означает, что его можно просто удалить: необходимо сохранить виртуальный контракт и размещение vtable.
Пользователь отдельно предпочитает вынести крупные нешаблонные game_graph реализации из include в .cpp, чтобы изменение тела не тянуло пересборку всех потребителей. Короткий header() внутри IGameGraph: `const CHeader& header() const { return m_header; }`. Не переносить шаблоны; в game_graph есть существующий .cpp и два разных graph-таргета, проверить выгрузку символов/линковку и hotpath.

### Empty / pragma-only / guard-only (17)

Lexical after removing comments, pragma once and simple matching include guard, excluding src/3rd-party. Legacy bundled GameSpy paths remain visible, not deletion targets. Include count by basename may be ambiguous.

| File | Lines | Kind | Includes |
| --- | --- | --- | --- |
| src/Layers/xrRenderDS_R0/stdafx.cpp | 0 | empty/pragma-only | none by basename |
| src/utils/mp_gpprof_server/libraries/gamespy/common/linux/gsSocketLinux.c | 0 | empty/pragma-only | none by basename |
| src/utils/mp_gpprof_server/libraries/gamespy/common/ps3/SpeexSpursTaskManager/PS3Types.h | 7 | guard-only | none by basename |
| src/utils/mp_gpprof_server/libraries/gamespy/common/win32/gsSocketWin32.c | 3 | empty/pragma-only | src/utils/mp_gpprof_server/libraries/gamespy/common/gsPlatformSocket.c; src/xrGameSpy/gamespy/common/gsPlatformSocket.c |
| src/utils/xrLevelBuilder/xrAI/Graph/graph_engine_inline.h | 0 | empty/pragma-only | none by basename |
| src/utils/xrLevelBuilder/xrLC/DetailLight/detail_slot_calculate.h | 5 | empty/pragma-only | src/utils/xrLevelBuilder/xrLC/DetailLight/detail_slot_calculate.cpp |
| src/utils/xrSE_Factory/object_item_script_inline.h | 10 | empty/pragma-only | none by basename |
| src/utils/xrSE_Factory/xrSE_Factory.h | 12 | guard-only | src/utils/xrSE_Factory/xrSE_Factory.cpp |
| src/xrGame/Legacy/StalkerPlanner/stalker_danger_planner_inline.h | 10 | empty/pragma-only | src/xrGame/Legacy/StalkerPlanner/stalker_danger_planner.h |
| src/xrGame/Legacy/StalkerPlanner/stalker_property_evaluators_inline.h | 9 | empty/pragma-only | src/xrGame/Legacy/StalkerPlanner/stalker_property_evaluators.h |
| src/xrGame/ai/monsters/pseudodog/pseudodog_psi_effector.h | 1 | empty/pragma-only | src/xrGame/ai/monsters/pseudodog/pseudodog_psi_effector.cpp |
| src/xrGame/alife_human_brain_save.h | 79 | empty/pragma-only | none by basename |
| src/xrGame/movement_manager_impl.h | 12 | empty/pragma-only | none by basename |
| src/xrGameSpy/gamespy/common/win32/gsSocketWin32.c | 3 | empty/pragma-only | src/utils/mp_gpprof_server/libraries/gamespy/common/gsPlatformSocket.c; src/xrGameSpy/gamespy/common/gsPlatformSocket.c |
| src/xrScripts/exports/script_ini_file_inline.h | 10 | empty/pragma-only | src/xrScripts/exports/script_ini_file.h |
| src/xrScripts/script_stack_tracker_inline.h | 10 | empty/pragma-only | src/xrScripts/script_stack_tracker.h |
| src/xrUI/Widgets/UITrackButton.h | 15 | empty/pragma-only | src/xrUI/Widgets/UITrackButton.cpp |

### Include-only translation units (49)

Review PCH, registration and CMake dependencies. Not proven dead files.

| File | Lines |
| --- | --- |
| src/Editors/LevelEditor/stdafx.cpp | 1 |
| src/Editors/xrECore/Props/FolderLib.cpp | 2 |
| src/Editors/xrECore/stdafx.cpp | 1 |
| src/Editors/xrEProps/stdafx.cpp | 1 |
| src/Layers/xrRenderPC_R4/particle_core/EditorLegacy/ParticleEffectActions.cpp | 4 |
| src/Layers/xrRenderPC_R4/stdafx.cpp | 10 |
| src/utils/mp_balancer/pch.cpp | 1 |
| src/utils/mp_configs_verifyer/pch.cpp | 1 |
| src/utils/mp_gpprof_server/libraries/gamespy/GP/gptest/StdAfx.cpp | 8 |
| src/utils/mp_gpprof_server/libraries/gamespy/ghttp/ghttpmfc/StdAfx.cpp | 8 |
| src/utils/mp_gpprof_server/libraries/gamespy/gt2/gt2test/StdAfx.cpp | 8 |
| src/utils/mp_screenshots_info/pch.cpp | 1 |
| src/utils/xrCompress/StdAfx.cpp | 1 |
| src/utils/xrDXT/StdAfx.cpp | 4 |
| src/utils/xrLevelBuilder/xrAI/Compiler/cl_collector.cpp | 12 |
| src/utils/xrLevelBuilder/xrAI/Compiler/compiler_build.cpp | 3 |
| src/utils/xrLevelBuilder/xrAI/StdAfx.cpp | 8 |
| src/utils/xrLevelBuilder/xrLC/CForm/cl_collector.cpp | 12 |
| src/utils/xrLevelBuilder/xrLC/Mesh/MeshStaic.cpp | 7 |
| src/utils/xrLevelBuilder/xrLC/StdAfx.cpp | 8 |
| src/utils/xrSE_Factory/StdAfx.cpp | 9 |
| src/xrCore/stdafx.cpp | 11 |
| src/xrCore/xr_shared.cpp | 23 |
| src/xrEngine/Effector.cpp | 11 |
| src/xrEngine/IGame_Menu.cpp | 2 |
| src/xrEngine/stdafx.cpp | 4 |
| src/xrGame/CustomOutfit_script.cpp | 4 |
| src/xrGame/EffectorShotX.cpp | 72 |
| src/xrGame/ElectricCurve.cpp | 4 |
| src/xrGame/ExoOutfit.cpp | 7 |
| src/xrGame/InventoryBox_script.cpp | 3 |
| src/xrGame/MilitaryOutfit.cpp | 7 |
| src/xrGame/PhysicObject_script.cpp | 4 |
| src/xrGame/ScientificOutfit.cpp | 7 |
| src/xrGame/WeaponAmmo_script.cpp | 4 |
| src/xrGame/ai/monsters/controller/controller_psy_hit_effector.cpp | 44 |
| src/xrGame/ai/monsters/pseudodog/pseudodog_psi_effector.cpp | 2 |
| src/xrGame/ai/monsters/snork/snork_jump.cpp | 178 |
| src/xrGame/inventory_item_script.cpp | 3 |
| src/xrNetServer/stdafx.cpp | 4 |
| src/xrPhysics/ODE/tri-colliderknoopc/dSortTriPrimitive.cpp | 2 |
| src/xrPhysics/ODE/tri-colliderknoopc/dTriCallideK.cpp | 15 |
| src/xrPhysics/StdAfx.cpp | 8 |
| src/xrRHI/RHIDriversExt.cpp | 3 |
| src/xrServer/xrDedicatedServerProc.cpp | 1 |
| src/xrServerCLI/xrDedicatedServerProc.cpp | 1 |
| src/xrSound/stdafx.cpp | 1 |
| src/xrUI/Widgets/UITrackButton.cpp | 17 |
| src/xrUI/stdafx.cpp | 1 |

### Special member split candidates (72)

AST inline definitions, lexical same-class name match to opposite special member in .cpp; templates excluded. Preserve destructor semantics and exports.

| Inline method | Opposite special member | Match |
| --- | --- | --- |
| src/Editors/LevelEditor/AI/level_spawn_constructor_inline.h:12CLevelSpawnConstructor::CLevelSpawnConstructor (const IGameGraph::SLevel &level, CGameSpawnConstructor *game_spawn_constructor, bool no_separator_check) | src/Editors/LevelEditor/AI/level_spawn_constructor.cpp:27 | same dir |
| src/Editors/LevelEditor/AI/patrol_path_storage_inline.h:11CPatrolPathStorage::CPatrolPathStorage () | src/Editors/LevelEditor/AI/patrol_path_storage.cpp:14 | same dir |
| src/utils/xrLevelBuilder/xrAI/Graph/game_graph_inline.h:26CGameGraph::CGameGraph (const IReader &_stream) | src/xrGame/game_graph.cpp:65 | cross-dir name only |
| src/utils/xrLevelBuilder/xrAI/Graph/game_graph_inline.h:11CGameGraph::CGameGraph (const char* file_name, u32 current_version) | src/xrGame/game_graph.cpp:65 | cross-dir name only |
| src/utils/xrLevelBuilder/xrAI/Spawn/level_spawn_constructor_inline.h:11CLevelSpawnConstructor::CLevelSpawnConstructor (const CGameGraph::SLevel &level, CGameSpawnConstructor *game_spawn_constructor, bool no_separator_check) | src/utils/xrLevelBuilder/xrAI/Spawn/level_spawn_constructor.cpp:35 | same dir |
| src/utils/xrLevelBuilder/xrAI/Spawn/patrol_path_storage_inline.h:11CPatrolPathStorage::CPatrolPathStorage () | src/utils/xrLevelBuilder/xrAI/Spawn/patrol_path_storage.cpp:15 | same dir |
| src/xrGame/agent_member_manager_inline.h:28CAgentMemberManager::CAgentMemberManager (CAgentManager *object) : m_last_throw_time (0), m_throw_time_interval (0) | src/xrGame/agent_member_manager.cpp:36 | same dir |
| src/xrGame/alife_schedule_registry_inline.h:11CALifeScheduleRegistry::CALifeScheduleRegistry () | src/xrGame/alife_schedule_registry.cpp:12 | same dir |
| src/xrGame/alife_storage_manager_inline.h:11CALifeStorageManager::CALifeStorageManager (xrServer *server, const char* section) : inherited (server,section) | src/xrGame/alife_storage_manager.cpp:39 | same dir |
| src/xrGame/alife_surge_manager_inline.h:11CALifeSurgeManager::CALifeSurgeManager (xrServer *server, const char* section) : inherited (server,section) | src/xrGame/alife_surge_manager.cpp:27 | same dir |
| src/xrGame/alife_switch_manager_inline.h:11CALifeSwitchManager::CALifeSwitchManager (xrServer *server, const char* section) : inherited (server,section) | src/xrGame/alife_switch_manager.cpp:47 | same dir |
| src/xrGame/attachable_item_inline.h:11CAttachableItem::CAttachableItem() | src/xrGame/attachable_item.cpp:36 | same dir |
| src/xrGame/attachment_owner_inline.h:11CAttachmentOwner::CAttachmentOwner() | src/xrGame/attachment_owner.cpp:16 | same dir |
| src/xrGame/client_spawn_manager_inline.h:11CClientSpawnManager::CClientSpawnManager () | src/xrGame/client_spawn_manager.cpp:18 | same dir |
| src/xrGame/danger_manager_inline.h:11CDangerManager::CDangerManager (CCreature *object) | src/xrGame/danger_manager.cpp:82 | same dir |
| src/xrGame/danger_object_inline.h:11CDangerObject::CDangerObject ( const CEntityAlive *object, const Fvector &position, u32 time, const EDangerType &type, const EDangerPerceiveType &perceive_type, const CObject *dependent_object ) | src/xrGame/danger_object.cpp:12 | same dir |
| src/xrGame/group_hierarchy_holder_inline.h:11CGroupHierarchyHolder::CGroupHierarchyHolder (CSquadHierarchyHolder *squad) | src/xrGame/group_hierarchy_holder.cpp:22 | same dir |
| src/xrGame/hit_memory_manager_inline.h:11CHitMemoryManager::CHitMemoryManager (CCreature *object, CAI_Stalker *stalker) | src/xrGame/hit_memory_manager.cpp:51 | same dir |
| src/xrGame/location_manager_inline.h:11CLocationManager::CLocationManager (CGameObject *object) | src/xrGame/location_manager.cpp:16 | same dir |
| src/xrGame/moving_object_inline.h:28const CEntityAlive &moving_object::object () const | src/xrGame/smart_cover_object.cpp:31 | same dir |
| src/xrGame/particle_params_inline.h:11CParticleParams::CParticleParams (const Fvector &tPositionOffset, const Fvector &tAnglesOffset, const Fvector &tVelocity) | src/xrGame/particle_params.cpp:12 | same dir |
| src/xrGame/patrol_path_manager_inline.h:12CPatrolPathManager::CPatrolPathManager (CRestrictedObject *object, CGameObject *game_object) | src/xrGame/patrol_path_manager.cpp:50 | same dir |
| src/xrGame/patrol_path_storage_inline.h:11CPatrolPathStorage::CPatrolPathStorage () | src/xrGame/patrol_path_storage.cpp:18 | same dir |
| src/xrGame/restricted_object_inline.h:11CRestrictedObject::CRestrictedObject (CCreature *object) | src/xrGame/restricted_object.cpp:24 | same dir |
| src/xrGame/script_abstract_action_inline.h:11CScriptAbstractAction::CScriptAbstractAction () | src/xrGame/script_abstract_action.cpp:12 | same dir |
| src/xrGame/script_action_condition_inline.h:18CScriptActionCondition::CScriptActionCondition (u32 dwFlags, double dTime) | src/xrGame/script_action_condition.cpp:12 | same dir |
| src/xrGame/script_action_condition_inline.h:11CScriptActionCondition::CScriptActionCondition () | src/xrGame/script_action_condition.cpp:12 | same dir |
| src/xrGame/script_animation_action_inline.h:34CScriptAnimationAction::CScriptAnimationAction (MonsterSpace::EScriptMonsterAnimAction tAnimAction, int index) | src/xrGame/script_animation_action.cpp:12 | same dir |
| src/xrGame/script_animation_action_inline.h:26CScriptAnimationAction::CScriptAnimationAction (MonsterSpace::EMentalState tMentalState) | src/xrGame/script_animation_action.cpp:12 | same dir |
| src/xrGame/script_animation_action_inline.h:20CScriptAnimationAction::CScriptAnimationAction (const char* caAnimationToPlay, bool use_animation_movement_controller) | src/xrGame/script_animation_action.cpp:12 | same dir |
| src/xrGame/script_animation_action_inline.h:11CScriptAnimationAction::CScriptAnimationAction () | src/xrGame/script_animation_action.cpp:12 | same dir |
| src/xrGame/script_effector_inline.h:11CScriptEffector::CScriptEffector (int iType, float time) : CEffectorPP (EEffectorPPType(iType),time,false) | src/xrGame/script_effector.cpp:14 | same dir |
| src/xrGame/script_effector_wrapper_inline.h:11CScriptEffectorWrapper::CScriptEffectorWrapper (int iType, float fTime) : CScriptEffector (iType, fTime) | src/xrGame/script_effector_wrapper.cpp:13 | same dir |
| src/xrGame/script_monster_action_inline.h:23CScriptMonsterAction::CScriptMonsterAction (MonsterSpace::EScriptMonsterGlobalAction action, CScriptGameObject *tObj) | src/xrGame/script_monster_action.cpp:13 | same dir |
| src/xrGame/script_monster_action_inline.h:17CScriptMonsterAction::CScriptMonsterAction (MonsterSpace::EScriptMonsterGlobalAction action) | src/xrGame/script_monster_action.cpp:13 | same dir |
| src/xrGame/script_monster_action_inline.h:11CScriptMonsterAction::CScriptMonsterAction () | src/xrGame/script_monster_action.cpp:13 | same dir |
| src/xrGame/script_movement_action_inline.h:46CScriptMovementAction::CScriptMovementAction (MonsterSpace::EScriptMonsterMoveAction tAct, CScriptGameObject *tpObjectToGo, float dist_to_end, MonsterSpace::EScriptMonsterSpeedParam speed_param) | src/xrGame/script_movement_action.cpp:144 | same dir |
| src/xrGame/script_movement_action_inline.h:38CScriptMovementAction::CScriptMovementAction (MonsterSpace::EScriptMonsterMoveAction tAct, Fvector *tPosition, float dist_to_end, MonsterSpace::EScriptMonsterSpeedParam speed_param) | src/xrGame/script_movement_action.cpp:144 | same dir |
| src/xrGame/script_movement_action_inline.h:29CScriptMovementAction::CScriptMovementAction (const EInputKeys tInputKeys, float fSpeed) | src/xrGame/script_movement_action.cpp:144 | same dir |
| src/xrGame/script_movement_action_inline.h:20CScriptMovementAction::CScriptMovementAction (MonsterSpace::EBodyState tBodyState, MonsterSpace::EMovementType tMovementType, DetailPathManager::EDetailPathType tPathType, Fvector *tPosition, float fSpeed) | src/xrGame/script_movement_action.cpp:144 | same dir |
| src/xrGame/script_movement_action_inline.h:11CScriptMovementAction::CScriptMovementAction (MonsterSpace::EBodyState tBodyState, MonsterSpace::EMovementType tMovementType, DetailPathManager::EDetailPathType tPathType, CScriptGameObject *tpObjectToGo, float fSpeed) | src/xrGame/script_movement_action.cpp:144 | same dir |
| src/xrGame/script_object_action_inline.h:31CScriptObjectAction::CScriptObjectAction (MonsterSpace::EObjectAction tObjectActionType) | src/xrGame/script_object_action.cpp:13 | same dir |
| src/xrGame/script_object_action_inline.h:25CScriptObjectAction::CScriptObjectAction (const char* caBoneName, MonsterSpace::EObjectAction tObjectActionType) | src/xrGame/script_object_action.cpp:13 | same dir |
| src/xrGame/script_object_action_inline.h:18CScriptObjectAction::CScriptObjectAction (CScriptGameObject *tpLuaGameObject, MonsterSpace::EObjectAction tObjectActionType, u32 dwQueueSize) | src/xrGame/script_object_action.cpp:13 | same dir |
| src/xrGame/script_object_action_inline.h:11CScriptObjectAction::CScriptObjectAction () | src/xrGame/script_object_action.cpp:13 | same dir |
| src/xrGame/script_particle_action_inline.h:34CScriptParticleAction::CScriptParticleAction (const char* caPartcileToRun, const CParticleParams &tParticleParams, bool bAutoRemove) | src/xrGame/script_particle_action.cpp:13 | same dir |
| src/xrGame/script_particle_action_inline.h:25CScriptParticleAction::CScriptParticleAction (const char* caPartcileToRun, const char* caBoneName, const CParticleParams &tParticleParams, bool bAutoRemove) | src/xrGame/script_particle_action.cpp:13 | same dir |
| src/xrGame/script_particle_action_inline.h:11CScriptParticleAction::CScriptParticleAction () | src/xrGame/script_particle_action.cpp:13 | same dir |
| src/xrGame/script_sound_action_inline.h:93CScriptSoundAction::CScriptSoundAction (const char* caSoundToPlay, const char* caBoneName, MonsterSpace::EMonsterHeadAnimType head_anim_type) | src/xrGame/script_sound_action.cpp:14 | same dir |
| src/xrGame/script_sound_action_inline.h:82CScriptSoundAction::CScriptSoundAction (MonsterSound::EType sound_type, int delay) | src/xrGame/script_sound_action.cpp:14 | same dir |
| src/xrGame/script_sound_action_inline.h:75CScriptSoundAction::CScriptSoundAction (MonsterSound::EType sound_type) | src/xrGame/script_sound_action.cpp:14 | same dir |
| src/xrGame/script_sound_action_inline.h:60CScriptSoundAction::CScriptSoundAction (CScriptSound *sound, Fvector *tPosition, const Fvector &tAngleOffset, bool bLooped, ESoundTypes sound_type) | src/xrGame/script_sound_action.cpp:14 | same dir |
| src/xrGame/script_sound_action_inline.h:48CScriptSoundAction::CScriptSoundAction (CScriptSound *sound, const char* caBoneName, Fvector const& tPositionOffset, const Fvector &tAngleOffset, bool bLooped, ESoundTypes sound_type) | src/xrGame/script_sound_action.cpp:14 | same dir |
| src/xrGame/script_sound_action_inline.h:37CScriptSoundAction::CScriptSoundAction (const char* caSoundToPlay, Fvector *tPosition, const Fvector &tAngleOffset, bool bLooped, ESoundTypes sound_type) | src/xrGame/script_sound_action.cpp:14 | same dir |
| src/xrGame/script_sound_action_inline.h:25CScriptSoundAction::CScriptSoundAction (const char* caSoundToPlay, const char* caBoneName, const Fvector &tPositionOffset, const Fvector &tAngleOffset, bool bLooped, ESoundTypes sound_type) | src/xrGame/script_sound_action.cpp:14 | same dir |
| src/xrGame/script_sound_action_inline.h:11CScriptSoundAction::CScriptSoundAction () | src/xrGame/script_sound_action.cpp:14 | same dir |
| src/xrGame/script_watch_action_inline.h:40CScriptWatchAction::CScriptWatchAction (CScriptGameObject *tpObjectToWatch, float vel1, float vel2) | src/xrGame/script_watch_action.cpp:23 | same dir |
| src/xrGame/script_watch_action_inline.h:31CScriptWatchAction::CScriptWatchAction (const Fvector &tTarget, float vel1, float vel2) | src/xrGame/script_watch_action.cpp:23 | same dir |
| src/xrGame/script_watch_action_inline.h:23CScriptWatchAction::CScriptWatchAction (SightManager::ESightType tWatchType, CScriptGameObject *tpObjectToWatch, const char* bone_to_watch) | src/xrGame/script_watch_action.cpp:23 | same dir |
| src/xrGame/script_watch_action_inline.h:17CScriptWatchAction::CScriptWatchAction (SightManager::ESightType tWatchType, const Fvector &tDirection) | src/xrGame/script_watch_action.cpp:23 | same dir |
| src/xrGame/script_watch_action_inline.h:11CScriptWatchAction::CScriptWatchAction (SightManager::ESightType tWatchType) | src/xrGame/script_watch_action.cpp:23 | same dir |
| src/xrGame/seniority_hierarchy_holder_inline.h:11CSeniorityHierarchyHolder::CSeniorityHierarchyHolder () | src/xrGame/seniority_hierarchy_holder.cpp:14 | same dir |
| src/xrGame/sound_memory_manager_inline.h:11CSoundMemoryManager::CSoundMemoryManager (CCreature *object, CAI_Stalker *stalker, CSound_UserDataVisitor *visitor) | src/xrGame/sound_memory_manager.cpp:48 | same dir |
| src/xrGame/space_restriction_composition_inline.h:11CSpaceRestrictionComposition::CSpaceRestrictionComposition (CSpaceRestrictionHolder *space_restriction_holder, shared_str space_restrictors) | src/xrGame/space_restriction_composition.cpp:25 | same dir |
| src/xrGame/space_restriction_holder_inline.h:11CSpaceRestrictionHolder::CSpaceRestrictionHolder () | src/xrGame/space_restriction_holder.cpp:20 | same dir |
| src/xrGame/space_restrictor_inline.h:11CSpaceRestrictor::CSpaceRestrictor () | src/xrGame/space_restrictor.cpp:25 | same dir |
| src/xrGame/squad_hierarchy_holder_inline.h:11CSquadHierarchyHolder::CSquadHierarchyHolder (CTeamHierarchyHolder *team) | src/xrGame/squad_hierarchy_holder.cpp:16 | same dir |
| src/xrGame/stalker_sound_data_inline.h:11CStalkerSoundData::CStalkerSoundData (CAI_Stalker *object) | src/xrGame/stalker_sound_data.cpp:14 | same dir |
| src/xrGame/stalker_sound_data_visitor_inline.h:11CStalkerSoundDataVisitor::CStalkerSoundDataVisitor (CAI_Stalker *object) | src/xrGame/stalker_sound_data_visitor.cpp:22 | same dir |
| src/xrGame/team_hierarchy_holder_inline.h:11CTeamHierarchyHolder::CTeamHierarchyHolder (CSeniorityHierarchyHolder *seniority_manager) | src/xrGame/team_hierarchy_holder.cpp:15 | same dir |
| src/xrScripts/exports/script_token_list_inline.h:12CScriptTokenList::CScriptTokenList () | src/xrScripts/exports/script_token_list.cpp:12 | same dir |
| src/xrServerEntities/server_entity_wrapper_inline.h:11CServerEntityWrapper::CServerEntityWrapper (CSE_Abstract *object) | src/xrServerEntities/server_entity_wrapper.cpp:37 | same dir |


<a id="headernames"></a>


## Именованные namespace в .h и магические маски

### P2: одна проверка конечности, три реализации

`src/xrPhysics/ODE/ContactValidity.h:8–10` commit 61597dfe4b (2026-12-29); `src/Editors/LevelEditor/Editor/Entry/Terrain/Terrain.cpp:75` и `src/Editors/LevelEditor/Editor/Scene/scene.cpp:376` commit fbb2a8411c (2026-11-22). Во всех трёх буквально одинаково:

```cpp
return (std::bit_cast<u32>(Value) & 0x7f800000u) != 0x7f800000u;
```

0x7f800000 — все биты экспоненты IEEE-754 binary32; NaN/Inf отбрасываются, subnormal допускается. Это осмысленная маска, но троекратно продублирована. CMake msvc.cmake:28 включает /fp:fast; std::isfinite не стоит без проверки подменять на неё. Существующая _valid(float) в xrCore/Template/_std_extensions.h:57 отвергает также subnormal, поэтому не эквивалентна. Рекомендация: одна общая битовая проверка finite с понятной именованной маской и тесты NaN/Inf, ±0, normal/subnormal, /fp:fast и прочих режимов. ContactValidity::LostPlane(bool,bool) — однострочная обёртка, единственный вызов dSortTriPrimitive.h:603; можно локально упростить после проверки условий. Contact/History/Vector реально используются в Physics.cpp:304,474 и dSortTriPrimitive.h. Сам named namespace не ошибка; заголовочный inline законен.

### Named namespace inventory: 677; new path/name: 523

Lexical scan of .h/.hpp/.inl/.hh/.hxx excluding third-party/xrGameSpy. New path/name may reflect moves; not proof of AI authorship. Anonymous scopes are listed separately.

*Полная таблица (677 строк) находится в HTML-аудите; вручную разобранные примеры сохранены выше.*


<a id="namespaces"></a>


## IX-Ray: безымянные namespace в .cpp и заголовках

Инвентаризация develop · исходный код не изменялся. Это места для проверки, а не автоматическое обвинение в AI или дефектах. Дата по git blame — дата назначения строки, не обязательно первого появления.

**242** namespace
**215** файлов с namespace
**2** вложенных
**242** с авторством в доступной истории
**6110** исходников и заголовков проверено

Авторы объявлений: ForserX: **94** · Himeko5170: **42** · Desert Cliff: **42** · Drombeys: **23** · mnelenpridumivat: **7** · FFx0001: **7** · skrigger: **7** · Aphile: **6** · kola2451: **4** · Shtrecker: **3** · wh1t3lord: **2** · VodkaNET: **1**
Git blame ограничен загруженной историей. Boundary не считается доказанным авторством. Вложенные блоки включены и отдельно, и в родительское тело. Тела реализаций раскрываются прямо в этом отчёте. Поскольку .cpp — строгий C++ AST, файлы без распознанной структуры не считаются автоматически чистыми.


*Развёрнутая инвентаризация кандидатов: см. соответствующую вкладку исходного HTML.*


<a id="functions"></a>


## Функции-кандидаты

Новые имена/изменённые сигнатуры с одно-двухоператорным телом в .cpp, прямым вызовом, диагностическим именем или проверкой имени секции. Старые проверки секций тоже сохранены. Автор по git blame указан для повышенного приоритета, а не приписан остальным.

Назад****Дальше


*Развёрнутая инвентаризация кандидатов: см. соответствующую вкладку исходного HTML.*


<a id="logicgroups"></a>


## Повтор имён ≠ повтор логики: проверка тел

Перепроверка всех 4 332 групп одноимённых функций по C++ AST. Доступны 26 433 уникальных записи из 27 018, 585 не удалось сопоставить с однозначным полным телом; 174 группы частично неполные. Сравнение токенов сохраняет идентификаторы, литералы, операторы, убирает пробелы и комментарии. Совпадение текста тела не доказывает одинаковую семантику при разных классах, перегрузках и virtual dispatch. Приоритет P2 только после проверки контракта.

**326** групп с нетривиальным точным телом (456 подгрупп)
**192** только близкие тела без длинного точного совпадения
**777** только короткие совпадения
**2 978** нет совпадения по порогам
**59** недостаточно тел

Ещё 581 пара близких тел среди групп, включая группы с точными повторами: минимум 24 токена, сходство SequenceMatcher ≥90%, Jaccard 4-грамм ≥72%, отношение длин ≥83%. Это фильтр кандидатов, не доказательство равенства. Не найденные совпадения не означают отсутствие семантических дублей. Короткие тела <24 токенов, включая getters и пустые overrides, не считаем доказанным дублированием. Исходный список имён сохранён отдельной вкладкой.

### Ручная проверка контекста и разные назначения

| Место | Вердикт |
| --- | --- |
| src/xrGame/ImUtils/InputManager.cpp:611,769 | GeneralKeyboardLayout::draw и GeneralMouseLayout::draw — 475 одинаковых токенов; данные и раскладка отличаются, алгоритм отрисовки совпадает. P2 кандидат общей реализации на параметрах, сохранив разные таблицы. |
| src/xrEngine/xr_level_controller.cpp:2085,2182,2217,2252 | Четыре fill_tips у CCC_Bind/BindGamepad/UnBind/UnBindGamepad. Одинаковые обход g_key_bindings, добавление action_name, вызов IConsole_Command::fill_tips; проверка idx > ActionSlotsCount внутри idx < ActionSlotsCount недостижима. P2 реальный дубль, команды остаются разные. |
| src/xrGame/smart_cover_detail.cpp:12; src/xrServerEntities/xrServer_Objects_ALife_Smartcovers.cpp:259 | parse_float — 130 одинаковых токенов, но разные модули и default args. Общая реализация только при совместимом API/линковке; bool перегрузка имеет иной контракт. |
| src/xrCore/Platform/{BSD,Linux,MacOS}/OSStrings.h | _strtoui64_l, _i64toa_s, _ui64toa_s, strcpy_s и другие имеют точные тела. P2 кандидат общих POSIX-реализаций, но не смешивать разные платформенные ABI/условия компиляции. |
| src/xrCore/FormatParsers/XML/xrXMLParser.cpp:363,370,378 | CXml::Read — 96,6% между перегрузками, но первая ищет от текущего узла, вторая от переданного start_node, третья читает найденный узел. Это осмысленное API, не удалять по имени или похожему телу. |
| src/xrGame/console_commands_mp.cpp:1664,1700 | CCC_Vote_Yes::Execute / CCC_Vote_No::Execute — 98,9%, разные решения; не эквивалентны и не являются основанием удалить команду. |
| src/xrGame/ai/monsters/boar/boar_state_manager.cpp:38; pseudogigant/pseudogigant_state_manager.cpp:35 | execute у разных монстров — 99,5%, но тип объекта/состояния различаются. Проверка на общий алгоритм возможна, замена одного другим недопустима. |

←→


*Развёрнутая инвентаризация кандидатов: см. соответствующую вкладку исходного HTML.*


<a id="groups"></a>


## Группы похожих и одинаковых функций

Одинаковое короткое имя в разных файлах — только сигнал. Одинаковые тела сопоставлены по токенам без пробелов/комментариев, ≥110 символов и ≥2 оператора. Перегрузки, одинаковые виртуальные API и платформенные реализации надо проверять отдельно. В каждой группе перечислены все найденные реализации.

Назад****Дальше


*Развёрнутая инвентаризация кандидатов: см. соответствующую вкладку исходного HTML.*


<a id="semicoloncheck"></a>


## P3 — лишние точки с запятой и пустые инструкции

**Ручная сверка:** `xrCore/Platform/BSD/OSThread.cpp:6`, `Linux/OSThread.cpp:43`, `MacOS/OSThread.cpp:6` — одинаковое `return sysconf(_SC_NPROCESSORS_ONLN);;`; `xrCore/Xr_ini.cpp:1160` — `Out = _strtoui64(C,nullptr,10);;`; `xrEngine/Effector.h:29` — `ProcessCam(...) {...};;`. Обычные style defects; не менять платформенную логику. Пример ложноположительного из частичного AST: `src/Editors/xrECore/Editor/EDetailModel.h:58` закрывает класс — точка с запятой нужна. Поэтому строки с макросами API/IC и ошибками разбора только кандидаты, даже если AST помечает их как после функции. Для сборки использовать предупреждения Clang -Wextra-semi, -Wempty-body и эквивалентные у MSVC.
AST первого уровня и вложенных инструкций по 6401 отслеживаемым исходникам и заголовкам src (без src/3rd-party); 2635 файлов с частичным разбором. Найдено 3467 кандидатов. Это инвентаризация, не доказательство AI и не автоисправление.
`void f() {};` — лишняя пустая декларация; одиночные `;` и `;;` вне управляющих конструкций часто не нужны. `for (;;)`, `class X {};`, `auto f = [] {};`, `do {} while(...);` не считать ошибками. Пустые if/while/for body выделены отдельно: иногда намеренное ожидание или пропущенное тело, проверять поведение. Макросы и условная компиляция требуют ручной проверки. Никаких изменений исходников.

- Empty control body — проверить намерение: 33

- Одиночный ;: 638

- Повторный ;: 63

- После блока: 973

- После пустой функции: 385

- После функции: 1375

*Полная таблица (3467 строк) находится в HTML-аудите; вручную разобранные примеры сохранены выше.*
