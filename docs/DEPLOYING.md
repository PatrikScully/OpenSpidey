# Put the browser version on a server

This sets up a server once. After that, every new version tag on GitHub goes to
the server by itself.

How it works: the server has the game files and a copy of this repository. On a
new tag, GitHub connects to the server and gives it the name of the tag. The
server builds the Docker image and replaces the old one. The game files never go
to GitHub.

**A public server shares the game with everybody.** The game belongs to Marvel,
Activision and others, and the legal notes on the page are not a permission.
Keep the password from step 5 until you have settled this.

## You need

- a server with Ubuntu 24.04 or Debian 13, 64 bit x86, and nothing else on ports
  80 and 443. I expect 4 GB of memory and 20 GB of free disk to be enough, but I
  have not measured the smallest size
- a domain that points to it. The examples use `openspidey.com`
- your own game files: `SpideyPC.exe`, `data.pkr`, `media.pkr`, `texture.dat`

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

    server# apt update && apt install -y git curl sudo
    server# curl -fsSL https://get.docker.com | sh
    server# docker compose version

With less than 4 GB of memory, add swap:

    server# fallocate -l 4G /swapfile && chmod 600 /swapfile
    server# mkswap /swapfile && swapon /swapfile
    server# echo '/swapfile none swap sw 0 0' >> /etc/fstab

## 3. Open the ports

Ports 80 and 443 have to be open. The certificate needs them. If you use `ufw`:

    server# ufw allow 22/tcp && ufw allow 80/tcp && ufw allow 443

Many providers also have a firewall in their web panel. Open the ports there too.

## 4. Make the user and the folders

    server# useradd -m -s /bin/bash deploy
    server# usermod -aG docker deploy
    server# install -d -o deploy -g deploy /opt/openspidey /opt/openspidey/game /opt/openspidey/extra
    server# sudo -u deploy git clone https://github.com/PatrikScully/OpenSpidey.git /opt/openspidey/source
    server# install -m 755 /opt/openspidey/source/platform/web/deploy.sh /opt/openspidey/deploy.sh

The script is a copy, so a new tag does not change it. When
`platform/web/deploy.sh` changes, run the last command again.

Copy the game files:

    pc$ cd /path/to/game
    pc$ scp -i ~/.ssh/your-key.pem SpideyPC.exe data.pkr media.pkr texture.dat root@SERVER:/opt/openspidey/game/

## 5. Settings and password

Make the file `/opt/openspidey/server.env`:

    SITE_ADDRESS="openspidey.com, www.openspidey.com"
    CONTACT="mailto:you@example.com"

`CONTACT` is where rights holders write to. It is public on the page. Leave out
names in `SITE_ADDRESS` that do not point to the server.

Set a password for the site. This command asks for it and prints a hash:

    server# docker run --rm -it caddy:2.11-alpine caddy hash-password

Put the hash in the file `/opt/openspidey/extra/password.caddy`. The name of the
user is `test` here:

    basic_auth {
        test PASTE_THE_HASH_HERE
    }

Every file in `extra` that ends in `.caddy` is added to the web server.

## 6. First start

    server# sudo -u deploy /opt/openspidey/deploy.sh main

This takes a tag or a branch. The version needs to have
`platform/web/compose.server.yml`, so older tags do not work. The first build is
slow, because it downloads the compiler and converts the movies. Later builds
reuse that.

Then open the site, log in as `test`, and check that:

- the version at the bottom is right
- **Play** loads the game, and there is picture and sound
- a save can be downloaded and uploaded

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

`WEB_HOST` has to be a repository variable. Without it the workflow does nothing.
Delete the file `openspidey-deploy` from your computer after this.

If you want to approve each deploy, add yourself as a required reviewer in the
environment.

The site address is also written in `.github/workflows/web.yml`. Change it there
if you use another domain or a fork.

## New versions

Push a tag. The workflow does the rest, next to the normal release:

    pc$ git tag v0.0.5 && git push origin v0.0.5

To go back to an older version, open Actions, web, Run workflow on GitHub. Choose
a tag under "Use workflow from" and write the version you want. Or on the server:

    server# sudo -u deploy /opt/openspidey/deploy.sh v0.0.5

If a build fails, the old version keeps running.

## Remove the password

Everybody can then play, so read the warning at the top again.

    server# rm /opt/openspidey/extra/password.caddy
    server# docker restart web-web-1

## When something is wrong

| Problem | Look at |
| --- | --- |
| The site does not answer | `docker ps`, then the firewall of the server and of the provider |
| No certificate | `docker logs web-web-1`. The domain has to point to the server and port 80 has to be open |
| The build stops with "Killed" | not enough memory, add swap (step 2) |
| The disk is full | `docker builder prune` removes old build data. The next build is slow again |
| GitHub says "Permission denied" | the public key in `/home/deploy/.ssh/authorized_keys` and the secret `WEB_SSH_KEY` |
| GitHub says "Host key verification failed" | `WEB_KNOWN_HOSTS` has to start with the same address as `WEB_HOST` |
| Take the site offline | `docker stop web-web-1` |
