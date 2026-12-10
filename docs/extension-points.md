# Extension points

The DLL provides generic mechanics. Everything that is game design (what a sword is, hit and crit formulas, what
"Heal" does) lives in the client, as data and callbacks. This page shows how a client plugs in. All code uses only
public headers.

```plantuml
@startuml
title Where the client plugs in
actor Client
participant FBattleController as C
Client -> C : SpawnUnit(..., weapons)\nRegisterAction(FActionDef)
Client -> C : OnResolveAttack = hook
Client -> C : AttackUnitWithWeapon(a, t)
C -> Client : OnResolveAttack(a, t, weapon) : FAttackResult
C -> C : apply damage, spend AP
C -> Client : OnUnitDamaged / OnUnitDied
C -> Client : OnUnitDidAttacked (Hit, Critical, UserValue)
Client -> C : PerformAction(unit, "heal", tile)
C -> Client : execute(unit, tile) : bool
C -> Client : OnUnitActionPerformed / OnActionPerformed(id)
@enduml
```

## Weapons (`Core/Weapon.h`)

A weapon is plain data: an inclusive Manhattan range band, damage, AP cost, an opaque `typeTag` and an opaque
`properties` map (might, hit, weight, durability... the DLL never reads them).

```cpp
FWeaponDef sword;
sword.id = "iron_sword"; sword.minRange = 1; sword.maxRange = 1; sword.baseDamage = 5; sword.apCost = 1;
sword.typeTag = 1;                          // the client's own "kind" number
sword.properties = {{"might", 5}, {"hit", 90}, {"weight", 5}};

FWeaponDef bow = sword;
bow.id = "short_bow"; bow.minRange = 2; bow.maxRange = 2;   // cannot hit adjacent units

FBattleController::FUnitData hero{"Hero", ETeams::Player, stats, turn, legacyWeapon, {1, 1}};
hero.weapons = {sword, bow};               // index 0 is equipped; replaces legacyWeapon

unit->EquipWeapon(1);                      // switch to the bow
controller.GetQueryController()->GetAttackArea(unit, tile, area);              // red overlay
controller.GetQueryController()->GetAttackableTargetsFrom(unit, tile, targets); // AI / "if I moved there"
```

## Attack resolve hook (`OnResolveAttack`)

One callback decides damage, hit and crit. Events and death handling still run through the normal path.

```cpp
controller.OnResolveAttack = [&](FBaseUnit& attacker, FBaseUnit& target, const FWeaponDef& weapon)
{
    FAttackResult r;
    const int32 might = weapon.properties.count("might") ? weapon.properties.at("might") : 0;
    const int32 hit = weapon.properties.count("hit") ? weapon.properties.at("hit") : 100;
    r.damage = might + attacker.GetAttribute("STR") - target.GetAttribute("DEF");
    r.hit = rng.Roll(100) < hit;           // randomness belongs to the client
    r.critical = r.hit && rng.Roll(100) < attacker.GetAttribute("CRIT");
    if (r.critical) r.damage *= 3;
    r.userValue = weapon.typeTag;          // forwarded in FBattleAttackEvent for the UI
    return r;
};

controller.OnUnitDidAttacked = [](const FBattleAttackEvent& e)
{
    if (!e.Hit) ShowText("Miss"); else if (e.Critical) ShowText("Critical!");
};

FAttackResult forecast = controller.PreviewAttack(attacker, target);   // battle forecast box, applies nothing
```

* A miss still spends AP and raises `OnUnitDidAttacked` (damage 0, `Hit == false`), but not `OnUnitDamaged`.
* The hook is never called for an illegal attack (wrong team, out of range, no AP, unarmed).
* Without a hook the built-in distance and aim formula is used.
* `PreviewAttack` calls the same hook, so the hook must be **pure for previews**: roll the RNG outside the hook
  (for example pre-roll per attack) or accept that a forecast and the real attack may differ. The DLL itself never
  consumes random numbers.

## Custom actions (`Core/Action.h`)

```cpp
FActionDef heal;
heal.id = "heal"; heal.name = "Heal"; heal.apCost = 1; heal.endsUnitTurn = true;
heal.canUse = [](const FBaseUnit& u) { return u.GetAttribute("MAG") > 0; };
heal.getTargets = [&](const FBaseUnit& u, std::vector<FGrid::FGridCoordinate>& out)
{
    // tiles of wounded allies in reach: for the UI and the AI, the DLL never calls this itself
};
heal.execute = [&](FBaseUnit& u, FGrid::FGridCoordinate tile)
{
    FBaseUnit* ally = controller.GetQueryController()->GetUnitAt(tile);
    if (!ally || ally->IsEnemy(&u)) return false;       // false = cancelled, nothing is spent
    ally->ReceiveHeal(u.GetAttribute("MAG"));
    return true;
};
controller.RegisterAction(heal);

std::vector<const FActionDef*> available;
controller.GetQueryController()->GetAvailableActions(unit, available);   // menu content
controller.PerformAction(unit, "heal", {3, 4});
```

`PerformAction` order: validate (current team, able to act, registered id, enough AP, `canUse`) → `execute` →
spend `apCost` → `OnUnitActionPerformed` and `OnActionPerformed(unit, id)` → if `endsUnitTurn`, `WaitUnit`
(`OnUnitWaited`). A "Wait" action is just `endsUnitTurn = true` with no `execute`.

Client-defined status effects derive from `FBaseStatusEffect` and are handed over with
`unit->AddStatusEffect(std::make_unique<MyEffect>(unit, typeId))`.

## Text mode (`Core/TextSequence.h`)

A story text (intro, chapter, ending) is a list of pages. The DLL runs the sequence; the client owns the text.
A page only carries a `textId` (resolved by the client: Lua table, localisation file...) and opaque `params`
(background, music, pace...).

```cpp
FTextSequence intro;
intro.OnPageShown = [&](const FTextPage& page, int32 index)
{
    ui.Draw(lookup(page.textId), page.params);   // the reference is valid only during this call
};
intro.OnFinished = [&] { ui.Close(); };

FTextPage p; p.textId = "intro_1"; intro.AddPage(p);
p.textId = "intro_2"; p.params["bg"] = 3; intro.AddPage(p);
intro.Start();          // OnPageShown(intro_1, 0)
intro.Advance();        // confirm pressed: OnPageShown(intro_2, 1)
intro.Skip();           // cancel pressed: OnFinished
intro.Reset();          // run it again (pages are kept)
```

Rules: callbacks fire after the state is updated; `Advance`/`Skip` called from inside a callback are queued, return
`true` and run after the callback returns (an auto-advance client is safe); `AddPage` is only accepted before `Start`;
the sequence never blocks or waits on a timer, pace is the client's job.

## Conversation mode (`Core/Conversation.h`)

A dialogue between characters is a graph of lines. The DLL runs the graph and records what the player chose; the
client owns the text, portraits and voice. A line only carries a `speakerId`, a `textId` (both resolved by the client)
and opaque `params` (mood, portrait...).

```cpp
FConversation talk;
talk.OnLineShown = [&](const FConversationLine& line)
{
    ui.Draw(lookupSpeaker(line.speakerId), lookupText(line.textId), line.choices.size());
};
talk.OnFinished = [&] { ui.Close(); };

FConversationLine hello; hello.id = "hello"; hello.speakerId = "captain"; hello.textId = "cap_hello";
talk.AddLine(hello);
FConversationLine offer; offer.id = "offer"; offer.speakerId = "captain"; offer.textId = "cap_offer";
offer.choices.push_back({ "accept", "answer", "trust", 1 });   // textId, next, attribute, value
offer.choices.push_back({ "refuse", "" });                      // empty next: ends the conversation
talk.AddLine(offer);
FConversationLine answer; answer.id = "answer"; answer.speakerId = "captain"; answer.textId = "cap_thanks";
talk.AddLine(answer);

talk.Start();           // validates the graph, OnLineShown(hello)
talk.Advance();         // confirm pressed: OnLineShown(offer)
talk.Choose(0);         // OnChoiceMade(offer, 0), trust = 1, OnLineShown(answer)
talk.Advance();         // after the last line: OnFinished
int32 trust = talk.GetResult().at("trust");
```

Rules: a line without choices is advanced with `Advance()` (to its `next`, else the following line in list order, else
the conversation ends); a line with choices waits for `Choose(index)`, and the index refers to the full list (the client
may hide choices but must pass the original index). `Advance` on a choice line, `Choose` on a plain line or with an index
out of range return `false` and change nothing. `Start()` returns `false` (and stays `NotStarted`) when the list is empty
or a `next` (line or choice) names an unknown id; loops are allowed. `AddLine` rejects an empty or duplicate id and is
only accepted before `Start`. Callbacks fire after the state is updated; `OnChoiceMade` fires before `OnLineShown` or
`OnFinished` of the target. `Advance`/`Choose`/`Skip` called from inside a callback are queued, return `true` when they
are valid for the current line, and run after the callback returns (checked again then). `Skip` finishes at once and
records nothing for the pending line; attributes already chosen stay in `GetResult()`. `Reset` clears state, result
and queue, and keeps the lines.

## Campaign (`Core/Campaign.h`)

A campaign is an ordered list of nodes (intro text, skirmish, conversation...). The DLL only sequences them; what a
node contains (story text, dialogue, map, units) is client data found through `resource`. `FCampaign` knows nothing
about `FBattleController`: the client forwards the result of each node.

```cpp
FCampaign campaign;
campaign.OnNodeEntered = [&](const FCampaignNode& node)
{
    switch (node.kind)
    {
    case ECampaignNodeKind::Text:         ui.ShowStory(node.resource);   break; // FTextSequence, then CompleteNode(Completed)
    case ECampaignNodeKind::Conversation: ui.ShowTalk(node.resource);    break; // FConversation, then CompleteNode(Completed)
    case ECampaignNodeKind::Skirmish:     StartSkirmish(node.resource);  break; // FBattleController
    case ECampaignNodeKind::Custom:       HandleCustom(node);            break;
    }
};
campaign.OnCampaignFinished = [&] { ui.ShowEnding(); };
campaign.OnCampaignFailed   = [&](const FCampaignNode& node) { ui.ShowGameOver(node.id); };

FCampaignNode intro; intro.id = "intro"; intro.kind = ECampaignNodeKind::Text; intro.resource = "story/intro";
campaign.AddNode(intro);
FCampaignNode map1; map1.id = "map_01"; map1.kind = ECampaignNodeKind::Skirmish; map1.resource = "maps/first_skirmish";
map1.onDefeat = "retreat";                     // optional route; without it a defeat fails the campaign
campaign.AddNode(map1);
// ... more nodes
campaign.Start();                              // validates routes, OnNodeEntered(intro)

// text node: from FTextSequence::OnFinished       -> campaign.CompleteNode(ECampaignOutcome::Completed);
// skirmish node: from FBattleController::OnWinnerDeclared
battle.OnWinnerDeclared = [&](ETeams winner)
{
    campaign.CompleteNode(winner == ETeams::Player ? ECampaignOutcome::Victory : ECampaignOutcome::Defeat);
};

campaign.SetAttribute("gold", 120);            // client flags (route, gold, survivors...)
FCampaign::FSnapshot save = campaign.Save();   // plain data: the client writes it (Lua table, JSON...)
campaign.Restore(save);                        // later: re-enters the saved node, OnNodeEntered fires
```

Next-node rule, in order: `Defeat` with `onDefeat` goes there, without it the campaign is `Failed`; `Completed` or
`Victory` with `onVictory` goes there; otherwise the next node in list order, and `Finished` after the last one.
A `Text` or `Conversation` node only accepts `Completed`, a `Skirmish` only `Victory` or `Defeat`, `Custom` accepts
any outcome; anything else returns `false` and changes nothing. `AddNode` rejects an empty or duplicate id and is only
accepted before `Start`. `Start()` returns `false` (and stays `NotStarted`) when the list is empty, it was already
started, or an `onVictory`/`onDefeat` names an unknown id. `GotoNode(id)` jumps while `InNode` without completing the
node it leaves (no `OnNodeCompleted`, the left node is not marked completed); unknown id returns `false`.
`CompleteNode`/`GotoNode` before `Start` or after `Finished`/`Failed` return `false`.

Callbacks fire after the state is updated, in this order: `OnNodeCompleted` (the node that ended, already moved on to
the next one), then `OnNodeEntered` / `OnCampaignFinished` / `OnCampaignFailed`. `CompleteNode`/`GotoNode` called from
inside a callback return `true` when valid and run after the callback returns (checked again then), so a node with
nothing to show can complete itself without unbounded recursion. `AddNode`, `Start` and `Restore` called from inside a
callback return `false`. `Reset()` is allowed anywhere, also inside a callback: it clears the state, the completed ids,
the attributes and the queue (nodes are kept) and stops the operation that was running. The `FCampaignNode&` passed to a
callback is valid only during that call.

`Save()` returns the state, the current node id (only while `InNode`), the completed ids in completion order and the
attributes. `Restore()` replaces all of that and returns `false`, changing nothing, if the current node or a completed
id is unknown, the snapshot is inconsistent (`InNode` without a node, another state with a node, a state value out of
range), or the campaign's routes are invalid. A restored `InNode` fires `OnNodeEntered`; restoring `Finished`/`Failed`
fires nothing. A completed id means `CompleteNode` ended that node with any outcome, so a defeated node is listed too.
Mid-skirmish saves are out of scope: a restored skirmish node restarts its map.

## Battle state history (`Core/BattleHistory.h`)

`FBattleHistory` keeps a list of compact battle states so the game can rewind. The client decides when to capture
(every turn phase, or after every action for a per-move undo) and attaches whatever it keeps outside the DLL (Lua
state, RNG seed) as an opaque blob. The DLL consumes no randomness, so a rewound battle replays identically if the
client restores its own RNG from that blob.

```cpp
FBattleHistory history;                          // FBattleHistory history(50) keeps only the last 50 records
battle.OnTurnStarted = [&](ETeams) { history.Capture(battle, lua.SaveState()); };
history.Capture(battle, lua.SaveState());        // the first phase (StartBattle fires no OnTurnStarted)

// Client-defined status effects the unit no longer has are rebuilt by the client:
battle.OnRestoreStatusEffect = [&](FBaseUnit& unit, uint8 type, uint32 ticks) -> std::unique_ptr<FBaseStatusEffect>
{
    return lua.MakeStatus(unit, type);           // must be built for `unit` with that type; ticks are set by the DLL
};
battle.OnStateRestored = [&](int32 turn, ETeams team) { ui.ReloadUnits(); };  // re-read unit pointers here

// Player asks to go back to the start of their previous turn:
std::vector<uint8> luaState;
if (history.RewindTo(battle, index, &luaState)) // drops every later record
{
    lua.LoadState(luaState);
}

uint64 now = battle.GetStateHash();              // same value a capture would store
int32 seen = history.FindByHash(now);            // last record with that state, -1 if none
```

What a record holds: turn, current team, `requireWait`, the next unit id, the tile layer (weights and tags) and for
every unit its profile (team, name, tag, max health, armor, aim, dodge, base AP/move), attributes, weapons, equipped
index, health, current AP/move, waited flag, grid position and status effects with their ticks. Not in a record:
callbacks, registered actions, `OnResolveAttack`. The client blob is stored with the record but is not part of the
hash.

Restore rules: the record is decoded and checked first; on failure (bad index, grid size mismatch, a client status
effect that cannot be rebuilt, or a call from inside any controller callback or hook) it returns `false` and nothing
changes. Units present now and in the record are updated in place, so their pointers stay valid; units spawned after
the record are destroyed; units missing now are recreated with the same id and wired to the controller events again.
Built-in `FStatusEffect` objects are rebuilt by the DLL; a client effect is kept when the unit still has an effect
object of that type, otherwise `OnRestoreStatusEffect` builds it. No per-unit or turn event fires during a restore;
`OnStateRestored` fires once at the end. `Capture` is allowed anywhere, including inside callbacks.

## The rule: hooks must not mutate the battle

| Callback | May mutate the battle? |
|---|---|
| `OnResolveAttack` (and `PreviewAttack`) | **No.** Read-only queries (`GetQueryController()`, unit getters) only. Asserted in debug builds: `SpawnUnit`, `MoveUnit`, `MoveUnitRaw`, `AttackUnitWithWeapon`, `AttackUnitRaw`, `HealUnitRaw`, `WaitUnit`, `PerformAction` and `EndTurn` trip an `assert` while the hook runs. |
| `FActionDef::canUse`, `getTargets` | **No.** They are queries; the DLL may call `canUse` while building a menu. |
| `FActionDef::execute` | **Yes.** It is the action itself and may call controller methods. It may also register or unregister actions. |
| `FTextSequence::OnPageShown`, `OnFinished` | Independent of the battle. May call `Advance`/`Skip` (queued until the callback returns). |
| `FConversation::OnLineShown`, `OnChoiceMade`, `OnFinished` | Independent of the battle. May call `Advance`/`Choose`/`Skip` (queued until the callback returns). |
| `FCampaign::OnNodeEntered`, `OnNodeCompleted`, `OnCampaignFinished`, `OnCampaignFailed` | Independent of the battle. May call `CompleteNode`/`GotoNode` (queued until the callback returns) and `Reset`. |
| `OnRestoreStatusEffect` | **No.** It runs while a restore is being checked; it only builds and returns the effect. A restore called from it is refused. |
| `OnStateRestored` | **Yes.** The restore is finished when it fires. |
| Event callbacks (`OnUnit*`, `OnTurn*`...) | Allowed but discouraged: they run in the middle of the operation that raised them. Prefer queueing the reaction and applying it afterwards. |

## Lifetime

* Callbacks are copied into the controller (`std::function`); they must outlive their captures. If a callback
  captures the controller or a unit by reference, do not let the controller outlive them.
* `const FWeaponDef*` from `GetEquippedWeapon()` and `const FActionDef*` from `GetAvailableActions` are only valid
  until the weapon list or the action registry changes.
* `AddStatusEffect(std::unique_ptr<...>)` transfers ownership to the unit; a rejected effect is destroyed.
* `FBattleHistory::Restore` destroys units spawned after the record: `FBaseUnit*` the client holds for them dangle
  afterwards. Re-read the unit list in `OnStateRestored`. A record only restores through the history that captured it
  (its bytes point into that history's pool).
