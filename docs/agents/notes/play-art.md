# Verify the playable checkout

Run `python tools/check_player_build.py --installed` from the checkout whose DLL will run. Git LFS does not cover ignored ThirdParty imports. The launcher warns about missing files but permits a fallback run. The installed check verifies package headers only.

Run the Unreal Python check in `tools/ue_check_flight_art.py` and the editor automation test `SAM3D.Crew.Bodies`. When copying source files, check the compile log. Copied modification times can leave older object code in the DLL. In a five-person scene expect ten station-specific meshes. Crew82 uses segmented joints, as described in [Crew82](../../crew/Crew82.md).

The world art log counts built static models. It does not establish what the camera saw. Dedicated vehicle meshes and basic models use different paths. Compare a rendered frame and the scene log before diagnosing a missing asset.
