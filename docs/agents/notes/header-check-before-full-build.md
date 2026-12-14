# Header check before a full simcore build

After editing simcore headers, build the `simcore_header_check` target first (about 20 s), then the full build:

```
cmake --build simcore/build --config Release --target simcore_header_check -- -m:4 -v:minimal
```

**Why:** the header check compiles every header on its own. A name from another namespace or a missing include fails
there in seconds, and the full build would stop at the same error much later. On 13 Dec 2026 an unqualified
`SegmentDistance2d` (it lives in `simcore::airwar`) in `campaign/mission_session.hpp` cost a restarted full build.

**How to apply:** any simcore header edit; fix the header check's errors before starting the long build.
