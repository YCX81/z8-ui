# Animation

The [session runtime](../runtime/z8_present.c) advances a transition from the owner's timestamp. Card packages can set its duration, easing and per-layer offsets. [Slate](../plugins/slate/slate.json) and [H22](../plugins/h22/h22.json) exercise that path.

Use this directory for the planned spring and keyframe engine. Keep animation state per page and output. Advance it in the owner update, return the next delay and draw the prepared state through the [backend](../sdk/z8_backend.h). Stop requesting frames when the transition settles. The current runtime does not include that engine.
