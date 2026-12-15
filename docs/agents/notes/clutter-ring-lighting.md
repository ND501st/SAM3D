# Lighting cost of the moving clutter ring

When ground-level views slow down, check the GPU profile for `LumenSceneUpdate` and its card capture count. The procedural ring rebuilds thousands of small, short-lived grass and reed instances as the camera moves. Switching off direct shadows on those instances alone left substantial work in the indirect lighting cache.

In the [river pass](../../scenery/REACHES.md), the same shoreline view took 77 ms per frame on the GPU while the water pass itself was under 1 ms in the sampled frame. That frame showed 300 card captures. Excluding the ring components from distance field lighting, dynamic indirect lighting contribution and ray tracing brought the same view down to about 15 ms per frame, with 37 card captures in the next profile. Plant distribution also changed between captures.

Keep this choice local to the small moving instances in `USimClutterRing`. Trees, buildings, bridge piers and other persistent, prominent objects contribute visible shading and reflections. Use the low channel and mudflat cameras together when checking subsequent changes, since a camera over the water alone can miss the problem.
