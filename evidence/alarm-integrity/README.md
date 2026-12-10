# Alarm Integrity Lab · synthetic host evidence

Candidate source commit: `dc99b7c8628664e8f9da1993115246abdcd1e2e6`.

Download `alarm-integrity-lab.html` using GitHub's raw file download. Open it locally in a browser. It contains the same scenario trace as `alarm-integrity-results.json` and runs without a server. The ZIP contains the original web version and JSON, with instructions for running a local server.

To inspect the history rollover, select **Disconnected reader and history rollover**, choose **Reconnect at end**, then move the slider to the end. The portable engine records 192 expected transitions. The returning model reader gets IDs 65 through 192 and reports 64 overwritten. The screenshot records that view in Chromium.

These data come from the Vigil C core and portable history readers on Linux, with synthetic inputs and seed 4242. The candidate's native QNX qualification remains pending. [Test report](../../docs/submission-final/TEST_REPORT.md).
