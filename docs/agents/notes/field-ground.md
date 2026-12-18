# Check field work on sloping ground

Keep the saved site in simulation map coordinates. For rendering, transform the horizontal point through the vehicle actor, query the drawn ground with the vehicle ignored, and transform that result back to its local frame. Use the same surface for the guided camera, the walking partner, any tools in hand, and the ends of a work site. A level patch can still be a metre away from the plane of a vehicle parked further up the slope.

For a reproduction, use the right side in [Field detail at Kesmark](../../crew/FIELD_DETAIL.md). Inspect the case, both wrists, the blade and the bank. Let a new view settle before taking a frame. A successful round trip through the hatches checks the mover, but cannot catch a waist-deep crew member or a roof clipping the camera.

A staging manifest describes the overlay. When testing a separate copy, include the underlying map and installed local content as well. Preserve asset licences. Require the expected scenario and the completion event in the log, as a failed map load can still exit with code zero.

Check ramp entry against the actual triangle buffers. The linked exercise uses five samples from the untouched approach to the rear floor. A matching camera and foot height can both be wrong when a tile still spans the hole. Keep an original per affected tile and always cut from it. Inspect the open doorway and the interior as well.
