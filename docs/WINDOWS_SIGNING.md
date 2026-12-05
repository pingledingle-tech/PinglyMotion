# Windows code signing: prepared, switched off

Windows shows a blue "Windows protected your PC" (SmartScreen) warning and "Unknown publisher" when someone starts a downloaded program that has no code-signing signature. The release workflow is prepared to sign `PinglyMotion.exe` and `pinglyscript.exe` through the free [SignPath Foundation](https://signpath.org) programme for open-source projects. It is **off** until the project owner has an approved SignPath project and turns it on. Parked idea: issue 146, [packages/PARKED.md](packages/PARKED.md).

This is separate from the signed update manifest ([RELEASE_SIGNING.md](RELEASE_SIGNING.md)), which stays exactly as it is: that signature lets PinglyMotion trust its own updates; this one lets Windows show who published the program.

## What the workflow does

In `.github/workflows/release.yml`, job `windows`, three steps run only when the repository variable `WINDOWS_CODE_SIGNING` is set to `signpath`:

1. Upload the two unsigned programs as the GitHub artifact `windows-unsigned` (kept 1 day).
2. Send it to SignPath with `signpath/github-action-submit-signing-request` (pinned by commit) and wait for the signed files. SignPath only signs after a person approves the request in SignPath.
3. Check with `Get-AuthenticodeSignature` that both files are validly signed, and put them into the package folder.

Then the `Zip` step makes the Windows zip, its SHA-256 and build provenance as before. When the variable is not set, the three steps are skipped and the release is the same as today (unsigned programs). When it is set and signing fails, the release fails and nothing is published.

The test build (`latest.yml`) and pull request builds are never signed: SignPath Foundation signs releases only.

## Settings it reads

| Name | Kind | Value |
|---|---|---|
| `WINDOWS_CODE_SIGNING` | repository variable | `signpath` turns signing on; anything else, or not set, leaves it off |
| `SIGNPATH_API_TOKEN` | repository secret | API token of the SignPath CI user (submitter) |
| `SIGNPATH_ORGANIZATION_ID` | repository variable | the SignPath organization id |
| `SIGNPATH_PROJECT_SLUG` | repository variable | for example `PinglyMotion` |
| `SIGNPATH_SIGNING_POLICY_SLUG` | repository variable | for example `release-signing` |
| `SIGNPATH_ARTIFACT_CONFIGURATION_SLUG` | repository variable | for example `initial` (empty uses the project's default configuration) |

The artifact configuration to paste into the SignPath project is in [`.signpath/artifact-configuration.xml`](../.signpath/artifact-configuration.xml): the uploaded artifact is a zip file holding the two `.exe` files, and both get an Authenticode signature.

## Steps only the project owner can do

No AI session applies, creates an account or uses the owner's identity. These steps are the owner's own:

1. Read SignPath Foundation's terms (<https://signpath.org/terms>) and apply (<https://signpath.org/apply>) as the project PinglyMotion, with the GitHub account `pingledingle-tech`. The application asks for contact details: the owner decides what to give.
2. Turn on two-factor login (MFA) on GitHub and on SignPath for everyone with signing rights (today only `pingledingle-tech`).
3. When approved: in SignPath, add the predefined trusted build system "GitHub.com" and link it to the project, paste the artifact configuration, create a CI user, and copy its API token.
4. In GitHub (Settings > Secrets and variables > Actions): add the secret and the variables from the table above.
5. Publish the code signing policy page (draft: [CODE_SIGNING_POLICY.md](CODE_SIGNING_POLICY.md)) and link it from the home page and the download page, with the line SignPath asks for (below). This is website text, so the owner reads it first.
6. Set `WINDOWS_CODE_SIGNING` to `signpath`. The next release tag is signed.

Line SignPath Foundation asks for on the download page: "Free code signing provided by [SignPath.io](https://signpath.io), certificate by [SignPath Foundation](https://signpath.org)".

## What signing does and does not do

- The certificate is issued to SignPath Foundation, not to a person, so no personal name appears in the signature. Windows shows SignPath Foundation as the publisher and PinglyMotion as the product.
- The SmartScreen warning does not vanish on the first day. Microsoft builds a reputation per certificate and file over weeks and many clean downloads. Signing makes that reputation carry over from one release to the next; unsigned files start from zero each time.
- It costs nothing. Each release waits until the owner approves the signing request in SignPath.

Tests: `tests/test_windows_signing.py` checks that signing is off unless the variable is set, the action is pinned, the zip is made after signing, and the artifact configuration names both programs.
