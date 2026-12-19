# Campaign stock and replay

A campaign save replays decisions against the theatre named in the file. Adding new columns to an
existing theatre changes object indices, timing and outcomes. Put new rules behind a new theatre file
and change the catalogue for new games. Exercise Continue on both sides of the change.

At the battery boundary, request a withdrawal with `AirCampaign::IssueStores` at the instant ownership
passes. The campaign records a successful withdrawal as an action. Recording an order, a second
scheduled delivery or a refusal as another issue can consume the load twice. Inside the campaign
clock, production, losses, transport, service and repair are already deterministic. Those need no
additional replay action. Keep the typed conservation check and compare individual holdings on replay.
See [campaign logistics](../../campaign/13_LOGISTICS.md).
