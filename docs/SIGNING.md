# Signing & notarizing the macOS build

Without these secrets, CI produces an **ad-hoc signed** build. It works on your own Mac after a one-time
`xattr` command (see `INSTALL-mac.txt`). With them, CI signs the plugin with your Developer ID and
notarizes it, so macOS opens it with no warning.

## 1. Create a Developer ID Application certificate
1. Enroll at <https://developer.apple.com/programs/> ($99/yr).
2. On your Mac: Xcode → Settings → Accounts → (your Apple ID) → Manage Certificates → **+** →
   **Developer ID Application**.
3. Open Keychain Access, find "Developer ID Application: Your Name (TEAMID)", right-click → **Export**
   → save as `cert.p12` with a password.

## 2. Create an app-specific password
<https://account.apple.com> → Sign-In and Security → App-Specific Passwords → generate one (label it
"notarytool").

## 3. Add repository secrets
GitHub repo → Settings → Secrets and variables → Actions → **New repository secret**:

| Secret | Value |
|---|---|
| `MACOS_CERTIFICATE` | output of `base64 -i cert.p12 \| pbcopy` (pasted) |
| `MACOS_CERTIFICATE_PWD` | the .p12 export password |
| `MACOS_SIGN_IDENTITY` | `Developer ID Application: Your Name (TEAMID)` |
| `APPLE_ID` | your Apple ID email |
| `APPLE_TEAM_ID` | the 10-character Team ID (developer.apple.com → Membership) |
| `APPLE_APP_PASSWORD` | the app-specific password |

The next push runs the **Sign with Developer ID** and **Notarize** steps automatically.
