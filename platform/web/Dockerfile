# syntax=docker/dockerfile:1

# The browser version of OpenSpidey with your own game files, ready to serve.
# From the root of the repository:
#
#   docker build -f platform/web/Dockerfile --build-context game=/path/to/game \
#     --build-arg VERSION=$(git describe --tags) -t openspidey-web .
#   docker run --rm -p 8080:8080 openspidey-web
#
# The game folder has SpideyPC.exe, data.pkr, media.pkr and texture.dat, or one
# ISO image of the disc. The image then contains the game, so keep it private.
#
# For the second game, Enter Electro, add --build-context sm2=/path/to/folder.
# The folder has the BIN/CUE image of the European PlayStation disc.
# For the PlayStation version of the first game, add --build-context ps1=/path
# with the BIN/CUE image of its European disc.
# For French, German, Italian and Spanish, add --build-context lang=/path with the
# BIN/CUE images of those PlayStation discs of the first game, and the French and
# German ones of Enter Electro.

FROM emscripten/emsdk:7.0.5 AS build
WORKDIR /src
# downloads and builds the ports once
RUN echo 'int main() { return 0; }' > /tmp/a.cpp \
 && em++ -pthread -sUSE_ZLIB=1 --use-port=sdl3 -sWASMFS=1 -sMIN_WEBGL_VERSION=2 -sMAX_WEBGL_VERSION=2 /tmp/a.cpp -o /tmp/a.js
COPY CMakeLists.txt ./
COPY src src
COPY platform platform
RUN emcmake cmake -B out -DCMAKE_BUILD_TYPE=Release -DSPIDEY_STANDALONE=ON -DSPIDEY_BACKEND=web \
 && cmake --build out -j"$(nproc)" \
 && mkdir /site \
 && cp out/openspidey.js out/openspidey.wasm platform/web/site/* /site/

# stands for the second game when nobody gives a folder for it
FROM scratch AS sm2
# and for the PlayStation disc of the first game
FROM scratch AS ps1
# and for the discs with other languages
FROM scratch AS lang

FROM python:3.13-slim-trixie AS assets
RUN apt-get update \
 && apt-get install -y --no-install-recommends ffmpeg brotli \
 && rm -rf /var/lib/apt/lists/*
COPY platform/launcher/assets.py platform/launcher/enter_electro.py platform/launcher/languages.py /tools/launcher/
COPY platform/web/prepare_assets.py /tools/web/
# only read, the original files do not end up in a layer
RUN --mount=type=bind,from=game,target=/game --mount=type=bind,from=sm2,target=/sm2 \
    --mount=type=bind,from=ps1,target=/ps1 --mount=type=bind,from=lang,target=/lang \
    python3 /tools/web/prepare_assets.py /game /assets /sm2 /ps1 /lang
# names the version of the converted files, deploy.sh compares it
RUN cd /tools && cat launcher/*.py web/prepare_assets.py | sha256sum | cut -c1-16 > /assets.key

FROM python:3.13-slim-trixie AS site
RUN apt-get update \
 && apt-get install -y --no-install-recommends brotli \
 && rm -rf /var/lib/apt/lists/*
COPY platform/launcher/assets.py platform/launcher/enter_electro.py platform/launcher/languages.py /tools/launcher/
COPY platform/web/prepare_assets.py /tools/web/
RUN cd /tools && cat launcher/*.py web/prepare_assets.py | sha256sum | cut -c1-16 > /assets.key
COPY --from=build /site /site
# VERSION=$(git describe --tags), CONTACT is a web address or mailto:name@example.com
ARG VERSION=
ARG CONTACT=
# counts visits with analyzati.com, empty for no counter
ARG ANALYZATI_ID=
COPY platform/launcher/config.py platform/web/brand.py /tools/web/
RUN python3 /tools/web/brand.py /site/index.html "$VERSION" "$CONTACT" "$ANALYZATI_ID"
# index.html is not in here, the server fills it in for each visit
RUN cd /site && for f in *.js *.css 404.html *.svg *.wasm; do brotli -q 11 -k "$f" && gzip -9 -k "$f"; done

# Everything without the game. GitHub builds this and sends it to the server.
FROM scratch AS bundle
COPY platform/web/Caddyfile /Caddyfile
COPY --from=site /assets.key /assets.key
COPY --from=site /site /site

# The web server with the converted game files, but without the page. It stays
# on the server as openspidey-assets, deploy.sh puts each new version on top.
FROM caddy:2.11-alpine AS server
COPY --from=assets /assets /srv/assets
COPY --from=assets /assets.key /etc/openspidey-assets
RUN adduser -D -u 1000 web && chown -R web:web /data /config
USER web
EXPOSE 8080
HEALTHCHECK --interval=30s --timeout=3s --start-period=5s CMD wget -q -O /dev/null http://127.0.0.1:8079/ || exit 1

FROM server
COPY platform/web/Caddyfile /etc/caddy/Caddyfile
COPY --from=site /site /srv
LABEL org.openspidey.web=1
