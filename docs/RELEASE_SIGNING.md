# Signed updates: format and key steps

PinglyMotion can install a new version by itself, but only when the update is signed with the project's own key (WP-03, "signed automatic client update"). This page says what is signed, how the program checks it, and the steps only the project owner can do: make the key pair and give the private key to GitHub.

The private key is never in the repository, never in an issue, a pull request, a chat or a note. No AI session makes, sees or stores it.

## What is signed

Every release gets two extra files next to the Windows zip and the AppImage:

- `update-manifest.txt`: a small text file that names the version and, for each platform, the file, its size in bytes and its SHA-256 checksum.
- `update-manifest.txt.sig`: the Ed25519 signature of the exact bytes of `update-manifest.txt`, in base64 on one line.

The manifest looks like this (one item per line):

```
pinglymotion-update 1
version 0.3.1-beta.2
file windows PinglyMotion-v0.3.1-beta.2-windows.zip 31234567 <64 hex digits, lower case>
file linux PinglyMotion-v0.3.1-beta.2-linux-x86_64.AppImage 98765432 <64 hex digits, lower case>
```

Rules (checked by `UpdateVerify::parseManifest` in `src/updateverify.cpp`): the first line exactly as above; `version` once, like `1.2.3` or `1.2.3-beta.4`; at least one `file` line, each platform (`windows`, `linux`) at most once; a file name has only letters, digits, `.`, `_` and `-` and does not start with `.`; size 1 byte to 1 GB; single spaces; `\n` or `\r\n` line ends; at most 16 KB.

## What the program checks, in this order

1. The signature over the exact manifest bytes, with the public key built into the program (`src/updatekey.h`). Nothing in an unsigned or changed manifest is read.
2. The manifest's format (above).
3. The version is newer than the running one. The same or an older version is refused, so an old signed release cannot be offered again (no downgrade). A release is newer than its betas (`0.3.0` is newer than `0.3.0-beta.9`).
4. After the download: the file's size and SHA-256 match the manifest exactly.

Only then, and only after the user chose "Update now" in the update window, is the update installed, when PinglyMotion closes: on Linux the AppImage file is replaced in one step (`UpdateInstall::replaceFile`); on Windows a small PowerShell script written by the program (`UpdateInstall::windowsHelperScript`) waits for the program to close, checks the zip's SHA-256 again, unpacks it next to the program folder and swaps the folders, keeping the old one as `<folder>-previous`. The offer can be turned off in Help > About ("Offer to download and install updates"). On any failure nothing is replaced and the old version keeps working. Tests: `pinglymotion_updateverify_tests` (folder `tests/updateverify`, with keys made inside the test and the RFC 8032 test vectors); fuzz target `fuzz_updatemanifest`.

The check uses Ed25519 from Monocypher (`thirdparty/monocypher/`, plain C, also builds for the web version). Signatures made by OpenSSL (`openssl pkeyutl -sign -rawin`) are standard Ed25519 and pass the check.

Until a public key is set in `src/updatekey.h`, the program never installs an update by itself; it only says that a new version exists and links to the download page.

## Steps for the project owner (once)

You need OpenSSL. On Windows it comes with Git for Windows: open "Git Bash". Do these steps on your own PC, not in a shared folder.

1. Make the key pair (one file, the private key):

   ```
   openssl genpkey -algorithm ed25519 -out pinglymotion-update-key.pem
   ```

2. Keep `pinglymotion-update-key.pem` safe and private: for example in your password manager as a secure note, plus one copy on a USB stick kept offline. Do not put it in the repository folder, cloud sync folders, e-mail or a chat. Anyone who has it can sign updates that every PinglyMotion will install.

3. Show the public key (64 hex digits; this one is not secret):

   ```
   openssl pkey -in pinglymotion-update-key.pem -pubout -outform DER | tail -c 32 | od -An -tx1 | tr -d ' \n'; echo
   ```

4. Give the private key to GitHub as a secret: on github.com open the repository, Settings > Secrets and variables > Actions > New repository secret. Name: `UPDATE_SIGNING_KEY`. Value: the whole content of `pinglymotion-update-key.pem`, including the `-----BEGIN PRIVATE KEY-----` and `-----END PRIVATE KEY-----` lines. Save. GitHub never shows it again; only the release workflow reads it.

5. Put the public key into the program: paste the 64 hex digits from step 3 into a chat and ask for "the public update key in src/updatekey.h" (an ordinary pull request), or change the line `#define PINGLYMOTION_UPDATE_PUBLIC_KEY_HEX ""` yourself.

6. Delete any other copy of the `.pem` file (for example in Downloads) once steps 2 and 4 are done.

From then on every release signs its manifest by itself. The release workflow skips signing, with a message in its log, while the secret is missing; such a release can still be downloaded by hand but is never installed automatically.

## If the key is lost or leaked

- **Lost** (no copy left): make a new pair (steps 1 to 6). Versions that have the old public key cannot check the new signatures, so their users download the next version once by hand; after that, automatic updates work again.
- **Leaked** (someone else may have it): delete the secret on GitHub at once (Settings > Secrets), then make a new pair as above and release a new version quickly. Say on the release page that the old key is no longer used.
