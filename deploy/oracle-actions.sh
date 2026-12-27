#!/usr/bin/env bash
# Install as /usr/local/bin/gloomthorn-deploy. The Actions SSH key is restricted
# to this command. Never evaluate or pass through arbitrary client input.
set -euo pipefail
umask 077
if [[ ! ${SSH_ORIGINAL_COMMAND:-} =~ ^deploy\ ([0-9a-f]{40})$ ]]; then
    echo "Only deploy <full main commit> is accepted." >&2
    exit 1
fi
export DEPLOY_COMMIT="${BASH_REMATCH[1]}"
cache="$HOME/.cache/bayou-server-build"
exec 9>"$cache/actions.lock"
flock -w 60 9

# A newer push may have arrived while this run waited in the workflow queue.
remote=$(git ls-remote --exit-code https://github.com/shoejunk/bayou.git refs/heads/main)
if [[ ${remote%%$'\t'*} != "$DEPLOY_COMMIT" ]]; then
    echo "Skipping superseded commit $DEPLOY_COMMIT."
    exit 0
fi

export TLS_SERVER_NAME=game.gloomthorn.com
certs="/etc/letsencrypt/live/$TLS_SERVER_NAME"
export TLS_CERT_FILE="$certs/cert.pem"
export TLS_CHAIN_FILE="$certs/chain.pem"
export TLS_KEY_FILE="$certs/privkey.pem"
export TLS_CA_FILE="$cache/source/deploy/ca/isrg-root-x1.pem"
export VERSION="actions-$(date -u +%Y%m%d%H%M%S)-$DEPLOY_COMMIT"

# Keep systemd journal entries and build details off the public Actions log.
log="$cache/actions.log"
previous=$(readlink -f /opt/bayou/current)
artifact="$cache/artifacts/$DEPLOY_COMMIT"
new_artifact=false
if [[ ! -e "$artifact" ]]; then new_artifact=true; fi
echo "Building and deploying $DEPLOY_COMMIT on Oracle."
if ! bash "$cache/source/deploy/deploy-cached-servers-linux.sh" >"$log" 2>&1; then
    echo "Oracle deployment failed. Inspect ~/.cache/bayou-server-build/actions.log on the host." >&2
    exit 1
fi
[[ $(readlink -f /opt/bayou/current) == "/opt/bayou/releases/$VERSION" ]]
for service in accounts cardserver gameserver matchmaking; do
    cmp "$cache/artifacts/$DEPLOY_COMMIT/bin/$service" "/opt/bayou/current/bin/$service"
    systemctl is-active --quiet "bayou-$service"
done
echo "Verified all four services and TLS checks for $VERSION."

# Bound disk use on the small VM. Only rotate releases created by this job,
# preserving its ten newest releases, the active target and the rollback target.
if $new_artifact; then touch "$artifact/.actions-created"; fi
shopt -s nullglob
releases=(/opt/bayou/releases/actions-*)
for ((i=0; i<${#releases[@]}-10; i++)); do
    old=${releases[i]}
    [[ $old =~ ^/opt/bayou/releases/actions-[0-9]{14}-([0-9a-f]{40})$ ]] || continue
    sha=${BASH_REMATCH[1]}
    [[ ! -L $old && $old != "$previous" && $old != "$(readlink -f /opt/bayou/current)" ]] || continue
    sudo -n rm -rf -- "$old"
    cached="$cache/artifacts/$sha"
    if [[ $sha != "$DEPLOY_COMMIT" && ! -L $cached && -f "$cached/.actions-created" &&
          $(cat "$cached/.bayou-commit") == "$sha" ]]; then
        rm -rf -- "$cached"
    fi
done
