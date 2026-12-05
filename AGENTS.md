# House Stuff development

- Work on a descriptive branch and review via a pull request. Build and test
  locally. Deliver device firmware from the reviewed checkout.
- Treat the user’s review in Codex as the review channel. Review the diff and
  verification results, then squash-merge the task PR when it is ready. Keep
  `master` protected and retain the remote task branch. Report any unresolved
  issue that prevents merging.
- Preserve behavior unless the task calls for a change. Prefer standalone
  functions, straightforward control flow, and existing libraries.
- Keep passwords, tokens, Matter setup codes, device exports, and provisioned
  binaries local. Hardware sensor IDs can be tracked.
- Test relay policy changes in simulation before testing physical outputs.
  Review InfluxDB schema or data changes before applying them.
- Use the wall-panel firmware guide for board builds. Report hardware checks
  separately from build and unit test results.
