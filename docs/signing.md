# Signing a release

Releases are signed with the owner's Certum Standard Code Signing
certificate, in the cloud through SimplySign, so Windows names the owner as
the publisher. Every signing session needs a one-time code from the
SimplySign phone app, so CI can't sign. Signing happens
on the owner's Windows PC, after CI has built and tested the release:

1. Pushing the tag `v<version>` runs the Release workflow. It builds and
   tests both architectures and attests the zips: a signed record that
   `release.yml` built them from that tag on GitHub's runners. Then it puts
   them on a **draft** release as `unsigned-*.zip`. Nobody else can see a
   draft.
2. On the PC, `tools/sign-release.sh` checks the attestations, signs the
   `.exe` in each zip, builds and signs the installers, writes `SHA256SUMS`,
   and replaces the draft's files with the signed ones.
3. You check the draft and publish it.

## Once: set up the PC

- **Git Bash**, from Git for Windows, and the **GitHub CLI** (`gh`), signed
  in with `gh auth login` as an account that can edit this repository's
  releases.
- **signtool**: from the [Windows SDK](https://developer.microsoft.com/windows/downloads/windows-sdk/),
  the "Windows SDK Signing Tools for Desktop Apps" feature is enough. The
  script finds the newest one, or set `SIGNTOOL`.
- **NSIS 3.13**, as CI uses (`choco install nsis --version 3.13.0`, or the
  installer from nsis.sourceforge.io).
- **SimplySign Desktop** from Certum, with the SimplySign app on your phone.
  While it's connected, your certificate is in Windows' certificate store as
  if on a smart card.

Find the certificate's thumbprint in PowerShell (with SimplySign Desktop
connected):

```powershell
Get-ChildItem Cert:\CurrentUser\My -CodeSigningCert | Format-List Subject, Thumbprint, NotAfter
```

The thumbprint isn't a secret. The certificate's private key stays with
Certum. Never put a PIN, a one-time code or a key file in this repository, a
script's arguments or CI.

## Each release

1. Merge the release pull request and push the tag, as before. Wait for the
   Release workflow to finish: its last job is "Create the draft release".
2. Connect SimplySign Desktop (it asks for a code from the phone app).
3. In Git Bash, in the repository:

   ```bash
   tools/sign-release.sh 0.5.0 <thumbprint>
   ```

   Add `--test-install` to also install, upgrade and uninstall the
   installer for your PC's architecture. That closes the app and
   uninstalls your installed copy at the end; your settings stay.
4. Open the draft it prints and check it has both zips, both setup files and
   `SHA256SUMS`, and no `unsigned-` files. Then publish it from the page, or:

   ```bash
   gh release edit v0.5.0 --repo kench/lcd-notifications --draft=false
   ```

If the script stops, nothing on the draft has changed (it uploads last).
Fix the problem and run it again.

## Trying it with a test certificate

`--from-run` signs the zips from any Release workflow run, a dry run included,
and uploads nothing. With a self-signed certificate, it tries the whole thing
before you buy the real one.

1. Make a test certificate, and trust it for your account only, so `signtool
   verify` accepts it (Windows asks you to confirm adding the root):

   ```powershell
   $cert = New-SelfSignedCertificate -Type CodeSigningCert -Subject "CN=LCD Notifications test" `
     -CertStoreLocation Cert:\CurrentUser\My -NotAfter (Get-Date).AddDays(30)
   Export-Certificate -Cert $cert -FilePath "$env:TEMP\lcdn-test.cer" | Out-Null
   Import-Certificate -FilePath "$env:TEMP\lcdn-test.cer" -CertStoreLocation Cert:\CurrentUser\Root | Out-Null
   $cert.Thumbprint
   ```

2. Run the Release workflow by hand (**Actions → Release → Run workflow**,
   on `main`), and note the run's ID from its URL (`…/actions/runs/<id>`).
3. Sign its files:

   ```bash
   tools/sign-release.sh <its version> <test thumbprint> --from-run <id>
   ```

   They end up in `build/release-<version>/out/`. A file's **Properties →
   Digital Signatures** shows the signature.
4. Remove the test certificate afterwards (Windows asks again):

   ```powershell
   Remove-Item Cert:\CurrentUser\My\<thumbprint>, Cert:\CurrentUser\Root\<thumbprint>
   ```

The timestamp comes from Certum's server either way. Set `LCDN_TIMESTAMP_URL`
to use another.
