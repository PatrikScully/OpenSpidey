#!/bin/bash
# Start one version on the server. docs/DEPLOYING.md has the setup.
#
#   deploy.sh v0.0.6 < bundle.tar
#
# bundle.tar is the "bundle" part of the Dockerfile, without the game. The game
# files are already on the server, in the image openspidey-assets.
# GitHub connects with a key that can only run this script. The version is then
# in SSH_ORIGINAL_COMMAND.
set -euo pipefail
home=/opt/openspidey
# sudo keeps the folder of root, and docker compose cannot read that
cd "$home"
version=${SSH_ORIGINAL_COMMAND:-${1:-}}

if ! [[ "$version" =~ ^v[0-9]+\.[0-9]+\.[0-9]+(-[A-Za-z0-9.-]+)?$ ]]; then
	echo "Give a version such as v0.0.6" >&2
	exit 1
fi

# one at a time
exec 9> "$home/deploy.lock"
flock -w 600 9

work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
tar -x --no-same-owner -C "$work"

have=$(docker run --rm --network none --entrypoint cat openspidey-assets /etc/openspidey-assets)
need=$(cat "$work/assets.key")
if [[ "$have" != "$need" ]]; then
	echo "$version needs new game files (openspidey-assets has $have, not $need)." >&2
	echo "Do step 5 of docs/DEPLOYING.md again, then run this again." >&2
	exit 1
fi

cat > "$work/Dockerfile" <<'END'
FROM openspidey-assets
COPY Caddyfile /etc/caddy/Caddyfile
COPY site /srv
LABEL org.openspidey.web=1
END
docker build --quiet --pull=false -t "openspidey-web:$version" "$work" > /dev/null

set -a
. "$home/server.env"
set +a
start() {
	IMAGE=$1 docker compose -f "$home/compose.yml" up -d --wait --wait-timeout 120
}
old=$(docker inspect -f '{{.Config.Image}}' openspidey-web-1 2> /dev/null || true)
if ! start "openspidey-web:$version"; then
	echo "$version does not start" >&2
	docker logs --tail 30 openspidey-web-1 >&2 || true
	if [[ -n "$old" ]]; then
		echo "Going back to $old" >&2
		start "$old"
	fi
	exit 1
fi
# old versions, the one that runs cannot be removed
docker image prune -af --filter label=org.openspidey.web > /dev/null
echo "$version is running"
