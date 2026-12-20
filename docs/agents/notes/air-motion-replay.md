# Checking campaign aircraft motion

Use the same executable, seed, duration and faction twice. Append `--coarse-review`
to the second supply_balance invocation. Removing only the motion rows from the
first recording should leave the second recording byte for byte. Comparing
summary counts alone can miss changed decisions. Measure elapsed time away
from concurrent builds.

Air defence may resolve an earlier point on a leg when that leg completes.
Buffer raid-member samples until the leg commits and truncate them at any
terminal loss. Verify the recorded times as well as the order of rows.
The objective viewer should place the shooter at its recorded launch point
and the target at a lethal endpoint. Check both sides of the impact while
scrubbing and repeat in a faction view to catch unintended disclosure.
Use `tools/review/audit.py` for record integrity and `tools/review/ground.cjs`
for playback. The individual engagement checks expect the first two library
entries to have the merge- prefix. Use the rwr- prefix to exercise receiver
filters, the two pilots' views and the objective join. Keep a recording that
ends on the first leg of a raid. Aircraft can emit, move and receive warnings
before the first waypoint. Their names and departure states must exist even
if that waypoint never commits. A passive warning has no range and must stay
out of the list of confirmed sightings and last targeting fixes.
