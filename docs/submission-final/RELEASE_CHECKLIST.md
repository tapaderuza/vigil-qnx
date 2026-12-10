# Release checklist · CONDITIONAL GO

**Engineering package ready for review. Submission remains blocked until there is target footage and native validation of the candidate.** Official deadline December 15, 2026 at 19:00 UTC. [Rules](https://qnx.devpost.com/rules).

| Gate | State |
|---|---|
| Branch, reviewable commits and preserved upstream | Candidate materials are tracked on the dedicated review branch |
| Official criteria, category, four prize amounts and non-stackability | Verified. [Prize matrix](../competition/COMPETITIVE_ANALYSIS.md) |
| English submission description, video script and judge instructions | Drafted. [Devpost](DEVPOST_FINAL.md) · [Storyboard](VIDEO_SCRIPT.md) · [Quickstart](JUDGE_QUICKSTART.md) |
| Functional host evidence and scope | Passed. [Test report](TEST_REPORT.md) · [Fault injection](FAULT_INJECTION_REPORT.md) |
| Exact candidate built and tested on QNX 8.0 | Blocked in current environment. Run unit checks, guest smoke, stalled/slow consumer and malformed IPC checks, HTTP contention and ability denial on a licensed guest |
| Tutorial on a new guest | Pending. Build and execute the three-update test, reconnect, negative cases and cleanup checks |
| Licence | Organizer explicitly permits application-own test counts. Keep raw/mixed QNX latency reports outside source control, public logs and footage. [Organizer response](https://qnx.devpost.com/forum_topics/45882-can-hackathon-entries-publish-latency-measurements-made-on-qnx-8-0) |
| Legal and account-level eligibility | Owner verifies entrant location, age, representation, conflicts, originality, third-party permissions, exact required fields and category/bonus entries |
| Public source URL and licence badge for candidate | Existing MIT repo. The public candidate is linked separately from main |
| Public YouTube demo under three minutes | Pending capture, caption review, owner approval and public visibility verification |
| Submit actual hackathon form | The existing public Devpost page lists QNX Global Hackathon under Submitted to. Confirm the revised version in the entrant account after qualification |

To switch to **GO**, require native functional passes on the exact candidate, a clean guest codelab run, the official public video field and owner approval. If there is no verified target footage or eligible submission at the deadline, mark **NO GO**. An earlier QNX run can support historical provenance and does not qualify candidate-specific changes.
