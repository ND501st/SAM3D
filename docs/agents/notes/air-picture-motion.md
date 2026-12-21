# Keep the motion sample independent of the latest display fix

When adding sources to a campaign air picture, test alternating radars and flight members on the same board.
The velocity estimator rejects observations less than ten seconds apart. Replacing its reference sample on
every display refresh can remove the controller's velocity estimate as sensor coverage improves.
Keep a separate baseline per receiving desk and aircraft. Drop it on track expiry.
Exercise this with the fast-update test in `test_review.cpp` and audit the actual receipt times with
`tools/review/air_picture.py`. [National air picture](../../campaign/23_AIR_COMMAND.md) describes the reporting hierarchy.
