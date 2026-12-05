# Code signing policy (draft, not published)

Draft for the page SignPath Foundation asks every signed project to publish. It becomes public only after the project owner has read it and SignPath has approved the project ([WINDOWS_SIGNING.md](WINDOWS_SIGNING.md)). Until then Windows releases are not code-signed.

---

## Code signing policy

Free code signing provided by [SignPath.io](https://signpath.io), certificate by [SignPath Foundation](https://signpath.org).

Windows releases of PinglyMotion (`PinglyMotion.exe` and `pinglyscript.exe` in the Windows zip) are signed. Only files built by GitHub Actions from this public repository's source, from a release tag on `main`, are signed (`.github/workflows/release.yml`). Test builds and pull request builds are not signed.

### Team roles

| Role | Members |
|---|---|
| Committers and reviewers | [pingledingle-tech](https://github.com/pingledingle-tech) (the project owner) |
| Approvers | [pingledingle-tech](https://github.com/pingledingle-tech) (the project owner) |

AI assistants prepare changes as pull requests. Every change reaches `main` only through a pull request with all required checks green; the owner approves each signing request by hand.

### Privacy

What the program sends over the network, and when (for example the update check, and the optional Aurora link and AI connection), is described in the [privacy page](https://pingledingle-tech.github.io/PinglyMotion/privacy.html) and [SECURITY_PRIVACY.md](SECURITY_PRIVACY.md).
