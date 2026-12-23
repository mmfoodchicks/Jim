# Report 47: eight more requests, the seed vault, five review findings (23 December 2026)

Not built in Unreal, not played. The offline check and the rule tests pass.

## Requests

110 of the 124 requests on the design sheet can be asked now, 102 before. The new ones
read things that came in with reports 41 to 45:

| Request | Asked when | Done when |
|---|---|---|
| Seed Ledger | one kind of crop on all the beds | two more crops tried out, three kinds planted |
| The Seed Vault | the head of the farm has level 3 | three crops in a seed vault for a day, the potato among them |
| Machine Bench Accuracy | a powered bench is due for service | it is serviced |
| Overbuilt and Brittle | six machines or more | all serviced, six spare parts in the stores, two days without a stop |
| Prisoner Protocol | somebody is held in the camp | questioned, then let go or taken in |
| Convoy Rules | a supply run of 200 m or more is set up | a player walked a leg with it, and a fallback place is on the map |
| Refugee Intake Queue | three people without a bunk | everybody has one, three were talked to, a sickbed stands |
| Caravan Route | something waits for goods and a depot stands far out | a supply run came home twice |

New measures in `QRDirectiveRules.h`: `Crops`, `Machines`, `Prisoners`, `Runs`. New acts
that are counted: `Serviced`, `Questioned`, `Settled`, `RunsDone`, `Convoys`. The rows are
written by `qr_append_leader_directives.py`; the coverage list is in
`Audits/2026-12-21/leader_directives_coverage.md`, with the reason for each of the 14 that
stay out.

## The Seed Vault (`PL_SEED_VAULT_T1`)

Research: Agriculture Tier 1. 6 scrap metal, 4 plate panels, 2 resin, 1 fastener set. Eight
stacks of what can be sown in a bed. It is a fourth kind of `AQRFoodStore` and stays out of
the list of stores (`UQRColonyActorIndex::Leave`), as the drying rack does. So porters,
cooks, meals, animals that smell food and raiders do not see it. Food ages at a twentieth.
To sow from it, take a piece in your hand and go to a bed.

## Review of the last round (one Fable, 5 findings)

| Finding | Done |
|---|---|
| "Put two of the capital's posts out of action" could ask for posts that stand empty for good once Imrie is out of office | only manned posts, or ones that were put out of action, are counted |
| A save from before the renaming of Voss forgets what became of him | nothing to do: no build that could write such a save has left this branch |
| Station 9 on the ship (eat and drink) did not notice a full player eating the ration | it does now |
| Station 6 passes by itself in a map without the placards | the log says so; the ship script places them |
| A camp left out for steep ground keeps its place in the plan | left as it is: a few loose finds lie on bare ground there |

The reviewer also asked whether item cards name fixed keys. They pass through `QRKeys::Say`
in the inventory and on the hover card. The journal's copy of the same text did not, and does
now.

A third look found that Convoy Rules could be asked with a run of 80 to 200 m, which is too short to
count, so the request stayed open for good. It is asked once a long enough run exists. The Seed Vault
needs four potatoes from Earth. They come from the starter beds, and from the Commonwealth by trade.

## To look at in play

- Build a Seed Vault. Put tubers in, sleep a night, count them.
- Let a powered bench wear past 25 %. A request for a service should come.
- Hold a prisoner, ask a question, let them go. The request should close.
- Walk a supply run out with the porter.
