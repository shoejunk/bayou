# Bayou Server Deployment

For Stripe-backed coin purchases, see [stripe-payments.md](stripe-payments.md).

The release services use these TCP ports:

- Accounts: `55000`
- Matchmaking: `55001`
- Game coordinator: `55002`
- Card server: `55004`
- Game sessions: `56000+`

The authoritative card database must already exist in the shared data
directory. The accounts and game services read their card source from
`/etc/bayou/gameserver.cfg`; by default they fetch the catalog from the
configured card server, which is backed by `/var/lib/bayou/shared/cards.db`.
The installer never copies a workspace-local card database into the deployment.

Account state remains in `/var/lib/bayou/shared/accounts.db`. Reusable starter-
deck definitions are stored separately in
`/var/lib/bayou/shared/starter_decks.db`; per-account starter-deck ownership
remains in `accounts.db`. On the first start after upgrading, the accounts
service copies existing definitions into `starter_decks.db` and removes the
legacy `starter_deck_cards` table only after the copy commits. The installer
also preserves or installs a pre-provisioned `starter_decks.db` when present.

## Build on Linux

```sh
bash deploy/build-servers-linux.sh
```

The default output is `dist/servers/bin`.

The build script reuses an existing CMake tree, keeps its original generator,
builds all four server targets in one sequential invocation, and automatically
uses `ccache` when it is installed. Sequential compilation remains the default
because the production Oracle VM is memory constrained.

## Fast Repeated Oracle Deployments

Use the cached deploy helper instead of creating a new clone and CMake tree for
every release. The first run still builds all dependencies. Later runs preserve
the dependency sources, CMake outputs, and (when installed) `ccache` objects,
so they normally compile only files affected by the new commit.

Run this as the normal Oracle deployment user from any trusted Bayou checkout
that contains the helper:

```sh
export DEPLOY_COMMIT=<full-40-character-origin-main-commit>
export TLS_CERT_FILE=/etc/letsencrypt/live/game.gloomthorn.com/cert.pem
export TLS_CHAIN_FILE=/etc/letsencrypt/live/game.gloomthorn.com/chain.pem
export TLS_KEY_FILE=/etc/letsencrypt/live/game.gloomthorn.com/privkey.pem
export TLS_CA_FILE="$(pwd)/deploy/ca/isrg-root-x1.pem"
export TLS_SERVER_NAME=game.gloomthorn.com
bash deploy/deploy-cached-servers-linux.sh
```

The helper stores its private cache at
`~/.cache/bayou-server-build` by default. It fetches the fixed HTTPS repository
URL, requires `DEPLOY_COMMIT` to exactly match the newly fetched `origin/main`,
and force-cleans only a marker-protected dedicated checkout. Completed artifacts
are stamped with the full commit before reuse. It then delegates activation to
`install-servers-linux.sh`, retaining certificate, hostname, key, service, TLS
handshake, and rollback checks. The private key remains outside the build cache.

Set `BAYOU_BUILD_ONLY=1` to prepare and verify artifacts without restarting
services. `BAYOU_BUILD_CACHE_ROOT` may point to another dedicated private cache
location; never point it at a developer checkout or shared directory. If an
incomplete artifact directory is detected, the helper refuses to delete it and
prints the exact path for manual inspection.

## Install as a Linux Service

### Production TLS prerequisites

Provision a certificate before deploying. The certificate must cover the DNS
name (recommended) or IPv4 address that clients use for all four services. Keep
the private key outside the repository. Prepare:

- a PEM leaf server certificate;
- its PEM intermediate certificate chain;
- its PEM private key;
- a PEM CA bundle that validates that chain; and
- the exact certificate identity, such as `game.example.com`.

The installer verifies expiry, chain trust, key correspondence, and hostname or
IP coverage before changing `/opt/bayou/current`. It installs the material under
`/etc/bayou/tls`, readable only as needed by the `bayou` service account, and
creates `/etc/bayou/tls.env` for all four systemd units.

Run this from a checkout of the repository on the Oracle Cloud VM:

```sh
export TLS_CERT_FILE=/etc/letsencrypt/live/game.gloomthorn.com/cert.pem
export TLS_CHAIN_FILE=/etc/letsencrypt/live/game.gloomthorn.com/chain.pem
export TLS_KEY_FILE=/etc/letsencrypt/live/game.gloomthorn.com/privkey.pem
export TLS_CA_FILE="$(pwd)/deploy/ca/isrg-root-x1.pem"
export TLS_SERVER_NAME=game.gloomthorn.com
sudo --preserve-env=TLS_CERT_FILE,TLS_CHAIN_FILE,TLS_KEY_FILE,TLS_CA_FILE,TLS_SERVER_NAME \
  bash deploy/install-servers-linux.sh
```

Set those five variables to the source files and certificate identity before
running the command. The installer performs TLS handshakes against ports
`55000`, `55001`, `55002`, and `55004` after restart. If a service or handshake
fails, it restores the prior release symlink and restarts the previous binaries.

After certificate renewal, rerun the installer with the renewed source files to
copy them into `/etc/bayou/tls` and validate the deployment.

Defaults:

- Versioned releases: `/opt/bayou/releases/<UTC timestamp>`
- Current release: `/opt/bayou/current`
- Shared data: `/var/lib/bayou/shared`
- Game-server config: `/etc/bayou/gameserver.cfg`
- Services: `bayou-accounts`, `bayou-cardserver`, `bayou-gameserver`,
  and `bayou-matchmaking`

Check the services:

```sh
systemctl status bayou-accounts bayou-cardserver bayou-gameserver bayou-matchmaking
journalctl -u 'bayou-*' -f
```

## Package the Windows client

The release client requires the public CA certificate and the same DNS name or
IP covered by the server certificate. The packaging script copies the CA as
`bayou-ca.pem` beside `SteamTactics.exe` and rewrites the packaged
`client_release.cfg` endpoints to the verified identity:

```powershell
.\deploy\package-client-release.ps1
```

The CA certificate is public and belongs in the client artifact; never provide
or package the server private key. Packaging fails before building if the
selected CA file is absent or the server identity is invalid.

The repository defaults already use `game.gloomthorn.com` and the official
ISRG Root X1 certificate, so the two environment variables are only needed when
changing certificate authorities or service identity.

Oracle Cloud VCN ingress rules must also allow TCP `55000-55002`, `55004`,
and the game-session range `56000-65535` from the intended client IP range.

The payment unit is installed but is not enabled automatically. Configure
`/etc/bayou/stripe.env` with the production Stripe key, persistent HTTPS
webhook signing secret, database path, listener address, and public URL before
enabling `bayou-payments`.

## Deploy Gloomthorn from GitHub Actions

Each push to `main` queues [the Gloomthorn workflow](../.github/workflows/itch.yml).
The workflow run number appears as `BUILD 123` on the title and main menu
screens and as `build-123` on `shoejunk/steam-tactics:windows`. Local builds
show `BUILD LOCAL` unless `GLOOMTHORN_BUILD_NUMBER` is set before building.

GitHub's `itch-windows` environment allows deployments from the `main` branch
and stores the Butler login in `BUTLER_API_KEY`. Rotate it in the environment
settings. The publish step waits for itch.io to finish processing the upload.
Re-run a failed job in Actions to retry with the same number. A retry skips
the upload if that version is already complete or a newer build is live.

The same workflow deploys the four Oracle services in parallel with the
client build. An Oracle run skips a queued commit if `main` has already
advanced. The host uses the cached helper above, checks the active binaries
against the commit's artifacts and keeps the last ten Actions releases plus
the active and previous releases. Only Actions-created releases and marked
build artifacts are rotated. The latest server build and service logs are in
`~/.cache/bayou-server-build/actions.log` on Oracle.

The `oracle-production` GitHub environment is restricted to the `main` branch.
Its `ORACLE_KNOWN_HOSTS` variable pins the verified SSH host key for
`game.gloomthorn.com`. Its `ORACLE_DEPLOY_KEY` secret is a dedicated SSH key.
The matching entry in the deployment user's `~/.ssh/authorized_keys` begins
with `restrict,command="/usr/local/bin/gloomthorn-deploy"`. This command
accepts only `deploy <full commit SHA>`. Install changes to the wrapper from
a trusted checkout on the host with
`sudo install -o root -g root -m 0755 deploy/oracle-actions.sh /usr/local/bin/gloomthorn-deploy`.
The wrapper requires the existing initialized server cache and the Let's
Encrypt paths shown above. The prior scheduled publisher is paused.

## Connect the Main Client Card Editor

The card editor is available from the main client after signing in with an admin account, on the Tools tab of the Admin screen. Point the client card server setting at the deployed card server.

On Windows PowerShell:

```powershell
$env:BAYOU_CARD_SERVER_HOST = "<oracle-vm-public-ip>"
.\build\Debug\SteamTactics.exe
```
