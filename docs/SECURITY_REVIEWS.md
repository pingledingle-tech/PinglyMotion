# Security reviews

PinglyMotion is a small hobby project. This page says which reviews have been
done, what they looked at, what was fixed and what is left, in plain words.
It does not list open weaknesses in detail. To report a problem, see
[SECURITY.md](../SECURITY.md).

Last updated: 29 November 2026.

## Honest limits

- All reviews were done inside the project, mostly by AI assistants working
  for the project owner. **None of them is an outside audit**, and the project
  has **no certification** of any kind.
- Most reviews read the code. Some findings were also checked by running the
  automated tests; others were only read.
- The release packages are not code-signed with a certificate.
  Automatic updates are signed (Ed25519); this is new and is being tested
  with 0.3.0-beta.3.

## Reviews done

| Date (2026) | Type | What it looked at |
|---|---|---|
| 14–18 November | Security review (AI-assisted, code reading) | File readers, remote control, MCP server, Aurora link, build workflows. Report: [SECURITY_AUDIT.md](SECURITY_AUDIT.md) |
| 20 November | Code quality review | Code quality and clean-up, not security. Report: [CODE_AUDIT.md](CODE_AUDIT.md) |
| 21 November | Second security review (AI-assisted, code reading) | New code since the first review, the workflows and the helper tools. Report: [SECURITY_AUDIT_21NOV.md](SECURITY_AUDIT_21NOV.md) |
| 21 November | Tool analysis | Test coverage, static analysis and duplicate code. Report: [CODE_ANALYSIS.md](CODE_ANALYSIS.md) |
| 23 November | Privacy page checked against the code | Every claim in [SECURITY_PRIVACY.md](SECURITY_PRIVACY.md) |
| 25 November | Product review (AI sessions, code reading) | File readers, local network and remote control, the script engine, privacy, licences, quality and tests, delivery and build chain, how AI agents are governed, and the website. The detailed notes are kept private; the findings were re-checked in a second pass. No critical or high findings |
| 26 November | Second opinion (ChatGPT) | How the Script Lab and the RLV tools behave. Not a security review |
| 29 November | Build and CI review (Antigravity) | Build failures, speed, caches and the build tool chain. Not a review of the program's code |
| 29 November | Follow-up check of all findings | Every finding above checked against the current code; the relevant automated tests were run on Linux |

## What has been fixed

In general terms, without details that would help an attacker:

- Crashes and hangs from very large or deeply nested input in the file
  readers and the script engine now stop with a clear limit.
- The local remote control refuses requests in more situations (while a
  dialog is open, too many connections, files outside the work folder).
- All GitHub Actions are pinned to exact versions; build steps that
  downloaded tools without a fixed version were tightened.
- Fuzz testing covers more of the file readers and keeps its findings
  between runs.
- The update check stops oversized answers, and updates are now signed and
  checked before they are installed.
- Third-party licence notices are shipped with the packages.
- The website: the download page says the files are not code-signed and how
  to check them; the front page is easier to use with a screen reader.
- Dependabot alerts and security updates are on.

## What is left

There are no open findings rated critical or high. Smaller hardening items
remain, mainly in these areas:

- the local remote control and the optional helper tools
- limits in a few file and text paths
- the build and release chain
- written rules for the AI agents that work on the project

They are worked on in the normal pull request flow.

## Standards

The reviews were **checked against the themes of** NIST SSDF, ISO/IEC 27001,
27002, 27701, 25010, 29119, 5230 and 42001, OWASP, CWE, DORA, OpenSSF
Scorecard, WCAG 2.2 AA and GDPR. This was used as a checklist of topics. It is
**not a certification** and **not an outside audit**, and it does not mean
the project complies with these standards.

Only two are covered by automated tests:

- **WCAG 2.2 AA**: colour contrast of the program's colours is tested on
  every change. Screen readers are not tested.
- **Ed25519 (RFC 8032)**: the update signature check is tested with the test
  vectors from the standard.
