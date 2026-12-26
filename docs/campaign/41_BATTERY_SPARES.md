# Pannonia's finite air defence reserve

The supply campaign starts with **24 repair lots, 18 model-specific component sets and 23 complete replacements**. Pannonia draws on the same opening inventory in either war. Quantities are fictional estimates based on the [campaign roster](../../data/command/oob_pannonia.json). For example, the force fields 16 P-18s and 36 generators. The reserve can replace just one of those radars and two generators.

## Opening inventory

| Store | Repair lots | Component sets, one each unless marked | Complete equipment |
|---|---:|---|---|
| Central ammunition depot | 7 | P-14, P-18 ×2, PRV-11, P-19, P-40 | P-18 ×1 |
| S-75 technical battalion | 4 | S-75 guidance radar | Generator ×1 |
| S-125 technical battalion | 4 | S-125 guidance radar, P-15 | Generator ×1 |
| 15th SAM technical battery | 4 | Osa 9A33 ×2, PU-12M, Kub radar | None |
| 3rd Army rear base | 5 | PU-12, Shilka ×2, SON-9, SON-30 | Ural truck ×20 |

A component set can repair one damaged example of its model. A P-18 component set cannot fix a P-14 or assemble a new P-18. No complete launcher, TELAR, gun, height finder or fire-control radar is held in the opening stores.

## How stock runs out

- A minor repair uses one lot and takes 48 hours after delivery. A moderate repair uses three lots and takes 14 days. Both also consume one matching component set for the models in the table. Mechanical work and site damage draw lots alone. Each missing workshop or field spares section adds one lot to its shipment.
- Engineers must find the required items together at one functioning depot with ordinary supplies, fuel and a route. A load can cover a subset of jobs. It is assigned to specific damaged assets and repair grades. Stock is spent at dispatch. A blocked order costs nothing. A cancelled or lost shipment cannot be reissued.
- Heavy losses are permanent. In detailed campaigns HQ can request a complete replacement for a reported write-off when a capability has been lost. The [equipment transfer rules](40_BATTERY_RECOVERY.md) still apply. A serviceable redundant unit can transfer existing equipment without increasing the national inventory. An issued vehicle keeps its own ID. A failed delivery can leave it parked outside the issue ledger.
- Damage can destroy stored items. Capture or total destruction removes every remaining item at that depot. Recovering a depot, producing general parts and receiving freight never refill the reserve. Each item obeys **opening = on hand + issued + lost in storage**. An item lost on the road stays in the issued count.

## Campaign Review and saves

Inspect a depot in objective view for its current balance, issues and storage losses. Inspect a damaged site for national shortages. A positive national total does not guarantee a complete load at one accessible depot. The dispatch log records issues. Individual complete replacements appear on the map during the transfer and under the receiving unit after installation.

The [supply theatre](../../data/air_war/theatre_pannonia_supply.json) defines absolute opening quantities in each store's `battery_stock`. Depot fill percentages affect general freight only. Campaign saves replay issues and losses from the same starting data. Saves from before this rule keep their previous repair policy. Standalone scenarios without the reserve and general aircraft, troop and civilian maintenance retain their existing supply rules.
