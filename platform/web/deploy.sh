#!/bin/bash
# Build and start one version on the server. docs/DEPLOYING.md has the setup.
#
#   deploy.sh v0.0.5     a tag
#   deploy.sh main       a branch, only by hand
#
# GitHub connects with a key that can only run this script. The version is then
# in SSH_ORIGINAL_COMMAND, and it has to be a tag.
set -euo pipefail
home=${OPENSPIDEY_HOME:-/opt/openspidey}
version=${SSH_ORIGINAL_COMMAND:-${1:-}}

if [[ "$version" =~ ^v[0-9]+\.[0-9]+\.[0-9]+(-[A-Za-z0-9.]+)?$ ]]; then
	ref="refs/tags/$version"
elif [[ -z "${SSH_ORIGINAL_COMMAND:-}" && "$version" =~ ^[A-Za-z0-9][A-Za-z0-9._/-]*$ ]]; then
	ref="refs/remotes/origin/$version"
else
	echo "Give a version tag such as v0.0.5" >&2
	exit 1
fi

# one at a time
exec 9> "$home/deploy.lock"
flock -w 1800 9

cd "$home/source"
git fetch --quiet --tags origin
git checkout --quiet --detach "$ref"

set -a
. "$home/server.env"
GAME_DIR=$home/game
EXTRA_DIR=$home/extra
VERSION=$(git describe --tags)
set +a

echo "Building $VERSION"
# the old version keeps running until the new image is ready
docker compose -f platform/web/compose.yml -f platform/web/compose.server.yml \
	up -d --build --wait --wait-timeout 120
docker image prune -f --filter label=org.openspidey.web > /dev/null
echo "$VERSION is running"
