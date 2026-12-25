# Put the browser version on a server

This sets up a server once. After that, every new version tag on GitHub goes to
the server by itself.

How it works: your computer converts the game files once and sends them to the
server. On a new tag, GitHub compiles the game, sends the page to the server, and
the server puts it on top of the game files. The game files never go to GitHub,
and the server compiles nothing.

**A public server shares the game with everybody.** The game belongs to Marvel,
Activision and others, and the legal notes on the page are not a permission.
Think about a password (step 6) until you have settled this.

## You need

- a server with Ubuntu 24.04 or Debian 13, 64 bit x86, and nothing else on ports
  80 and 443. 1 CPU, 1 GB of memory and 10 GB of free disk are enough
- a domain that points to it. The examples use `openspidey.com`
- Docker on your computer, and your own game files: `SpideyPC.exe`, `data.pkr`, `media.pkr`, `texture.dat`.
  For Enter Electro also the BIN/CUE image of your European PlayStation disc,
  and the same for the PlayStation version of the first game

Commands with `pc$` run on your computer, the ones with `server#` run as root on
the server. Do not copy these two marks. Replace `SERVER` with its address.

## 1. Connect

    pc$ ssh -i ~/.ssh/your-key.pem root@SERVER

ssh wants the key to be private. If it says the permissions are too open, run
`chmod 600 ~/.ssh/your-key.pem`.

Look at the server before you change it. The last command should show no program:

    server# free -h; df -h /; docker ps
    server# ss -ltnp '( sport = :80 or sport = :443 )'

## 2. Install Docker

    server# apt update && apt install -y curl
    server# curl -fsSL https://get.docker.com | sh
    server# docker compose version

With less than 2 GB of memory, add swap:

    server# fallocate -l 2G /swapfile && chmod 600 /swapfile
    server# mkswap /swapfile && swapon /swapfile
    server# echo '/swapfile none swap sw 0 0' >> /etc/fstab

## 3. Open the ports

Ports 80 and 443 have to be open. The certificate needs them. If you use `ufw`:

    server# ufw allow 22/tcp && ufw allow 80/tcp && ufw allow 443

Many providers also have a firewall in their web panel. Open the ports there too.

## 4. Make the user and the folders

    server# useradd -m -s /bin/bash deploy
    server# usermod -aG docker deploy
    server# install -d -o deploy -g deploy /opt/openspidey
    server# install -d /opt/openspidey/extra

Copy the two files for the server, from the root of the repository:

    pc$ scp -i ~/.ssh/your-key.pem platform/web/deploy.sh root@SERVER:/opt/openspidey/deploy.sh
    pc$ scp -i ~/.ssh/your-key.pem platform/web/compose.server.yml root@SERVER:/opt/openspidey/compose.yml

A new tag does not change them. When they change in the repository, copy them
again.

Make the file `/opt/openspidey/server.env`. Leave out names that do not point to
the server:

    SITE_ADDRESS="openspidey.com, www.openspidey.com"

## 5. Send the game files

This converts the movies and voices, and sends about 330 MB. For Enter Electro
add `--build-context sm2=/path/to/enter-electro` to the first command, then it
is about 480 MB. [WEB_PORT.md](WEB_PORT.md) says what has to be in that folder:

    pc$ docker build -f platform/web/Dockerfile --target server --build-context game=/path/to/game -t openspidey-assets .
    pc$ docker save openspidey-assets | gzip -1 | ssh -i ~/.ssh/your-key.pem root@SERVER docker load

You only do this again when a version converts the files in another way. The
deploy then stops and says so, and the old version keeps running. The version that
brings Enter Electro is one of these, with or without the second game.

For the PlayStation version of the first game add
`--build-context ps1=/path/to/disc` in the same way. It is about 190 MB more.

For the other languages of the first game add `--build-context lang=/path/to/discs`
in the same way.

To add or remove one of these later, do this step again and then step 6 or a
new deploy. The page shows the choice when the files are there.

## 6. First start

    pc$ V=$(git describe --tags)
    pc$ docker build -f platform/web/Dockerfile --target bundle --build-arg VERSION=$V --build-arg ANALYZATI_ID=ZwSg9rf6GA --output type=tar,dest=bundle.tar .
    pc$ ssh -i ~/.ssh/your-key.pem root@SERVER sudo -u deploy /opt/openspidey/deploy.sh $V < bundle.tar

Open the site and check that the version at the bottom is right, and that **Play**
loads the game with picture and sound.

For a password, make a hash with `docker run --rm -it caddy:2.11-alpine caddy
hash-password` and put it in `/opt/openspidey/extra/password.caddy`. The name of
the user is `test` here. Then run `docker restart openspidey-web-1`:

    basic_auth {
        test PASTE_THE_HASH_HERE
    }

Every file in `extra` that ends in `.caddy` is added to the web server. Remove
the file and restart again to open the site for everybody.

## 7. Deploy from GitHub

Make a key only for this. It gets no password, because GitHub has to use it:

    pc$ ssh-keygen -t ed25519 -N '' -C openspidey-deploy -f openspidey-deploy
    pc$ cat openspidey-deploy.pub

Add it on the server. This key can only run the deploy script, nothing else:

    server# install -d -m 700 -o deploy -g deploy /home/deploy/.ssh
    server# echo 'restrict,command="/opt/openspidey/deploy.sh" PASTE_THE_PUBLIC_KEY_HERE' > /home/deploy/.ssh/authorized_keys
    server# chown deploy:deploy /home/deploy/.ssh/authorized_keys
    server# chmod 600 /home/deploy/.ssh/authorized_keys

Get the key of the server, so GitHub knows it talks to the right one:

    server# for f in /etc/ssh/ssh_host_*_key.pub; do echo "SERVER $(cut -d' ' -f1,2 $f)"; done

On GitHub open Settings, Environments and make the environment `web`. Under
"Deployment branches and tags" allow only tags like `v*`. Then add:

| Kind | Name | Value |
| --- | --- | --- |
| Environment secret | `WEB_SSH_KEY` | the whole file `openspidey-deploy` |
| Environment secret | `WEB_KNOWN_HOSTS` | the lines from the last command |
| Repository variable (Settings, Secrets and variables, Actions) | `WEB_HOST` | the address of the server, the same as `SERVER` |

The repository variable `WEB_CONTACT` is optional, for example
`mailto:you@example.com`. Rights holders write to it, and it is public on the
page. Without it the page links to the GitHub issues.

The workflow also has the id of the visit counter of openspidey.com
(`ANALYZATI_ID`). Remove or change it if you use a fork. Without it the page counts
nothing.

`WEB_HOST` has to be a repository variable. Without it the workflow does nothing.
Delete the file `openspidey-deploy` from your computer after this.

If you want to approve each deploy, add yourself as a required reviewer in the
environment.

The site address is also written in `.github/workflows/web.yml`. Change it there
if you use another domain or a fork.

## New versions

Push a tag. The workflow does the rest, next to the normal release. The tag needs
to have this workflow in it, so v0.0.5 and older do not work:

    pc$ git tag v0.0.6 && git push origin v0.0.6

To go back to an older version, open Actions, web, Run workflow on GitHub. Choose
a tag under "Use workflow from" and write the version you want. GitHub shows this
button only when the workflow is on the main branch.

If a build fails or the new version does not start, the old one keeps running.

## When something is wrong

| Problem | Look at |
| --- | --- |
| The site does not answer | `docker ps`, then the firewall of the server and of the provider |
| No certificate | `docker logs openspidey-web-1`. The domain has to point to the server and port 80 has to be open |
| The deploy says it needs new game files | do step 5 again |
| The disk is full | `docker system df`, then `docker builder prune` |
| GitHub says "Permission denied" | the public key in `/home/deploy/.ssh/authorized_keys` and the secret `WEB_SSH_KEY` |
| GitHub says "Host key verification failed" | `WEB_KNOWN_HOSTS` has to start with the same address as `WEB_HOST` |
| Take the site offline | `docker stop openspidey-web-1` |
