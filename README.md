# Red & Black

A two-player card duel. Each player picks a colour, red or black, then plays two cards a
round from a hand of seven: attacks, pure attacks, defends, disables and heals. Every round is
on a timer. Bring your rival from 30 HP to 0 to win. Play against the computer, or against a
friend over the network.

Written in C++23 with [raylib](https://www.raylib.com/). The full rules are in
[GAME_DESIGN_RULES.md](GAME_DESIGN_RULES.md), and the design of the networking is in
[Architecture-notes.md](Architecture-notes.md).

## Screenshots

<img width="1012" height="640" alt="Screenshot From 2026-11-30 23-43-32" src="https://github.com/user-attachments/assets/656683bb-cb05-445b-94e2-1a22a32f6aec" />

<img width="1012" height="640" alt="Screenshot From 2026-11-30 23-43-22" src="https://github.com/user-attachments/assets/44877bf8-6690-4a27-bb3d-deb3e45e8bbf" />

<img width="1012" height="640" alt="Screenshot From 2026-11-30 23-42-44" src="https://github.com/user-attachments/assets/1b6a9f2f-5fe3-4fd5-9a48-2f1d8d3d4aa0" />

https://github.com/user-attachments/assets/d891c3c5-af17-4ef1-8ee9-0393ae40de3c

## What gets built

| Program | What it is |
|---|---|
| `genesis` | The game: menus, single player, and the multiplayer client. |
| `genesis_server` | The multiplayer server. It holds one match for two players and runs the rules. `genesis` starts it for you when you press **Host Server**. It has no window, so it can also run on its own or in a container. |
| `genesis_tests` | Unit tests for the rules and the networking. |

## Building on Linux

You need a C++23 compiler (GCC 14 or newer), CMake 3.15 or newer, and [Conan 2](https://conan.io/).

```sh
conan profile detect                     # first time only
conan install . --output-folder=build --build=missing -s build_type=Debug \
    -c tools.system.package_manager:mode=install
cmake -B build -DCMAKE_TOOLCHAIN_FILE=build/conan_toolchain.cmake -DCMAKE_BUILD_TYPE=Debug
cmake --build build
```

Then:

```sh
./build/genesis          # play
./build/genesis_tests    # run the tests
```

## Playing over the network (LAN)

1. **Host:** open **Multiplayer**, press **Host Server**, then **Launch**. You wait at the table
   for the other player.
2. **Other player:** open **Multiplayer**, type the host's IP address (for example
   `192.168.1.42`; the port defaults to `7777`, or write it as `192.168.1.42:7777`), and press
   **Join**.

Things to check:

- **Keep the programs together.** The host needs `genesis_server` in the same folder as
  `genesis`. A player who only joins needs just `genesis`.
- **Open the port.** The host's firewall must allow TCP port 7777. On Fedora:
  `sudo firewall-cmd --add-port=7777/tcp`. On Ubuntu with ufw: `sudo ufw allow 7777/tcp`.

## Docker

The [Dockerfile](Dockerfile) has two images you can build:

| Target | What it contains |
|---|---|
| `server` | Only `genesis_server`, built in Release on a small Ubuntu image. Good for hosting a match on a machine with no screen. |
| `client` | The full toolchain plus a `genesis` build, at `/app/build/genesis`. |

### Running the server in a container

```sh
docker build --target server -t genesis-server .
docker run --rm -p 7777:7777 genesis-server
```

Players join it from the game with the address of the machine running the container. To use
a different port, add it as an argument to the run command, for example
`... genesis-server genesis_server 8000` together with `-p 8000:8000`.

### Running the game in a container

You can run the game through the container by passing it your display server. Mount the
X11 socket and set `DISPLAY` so the game opens its window on your desktop; this also works
under Wayland, through XWayland. Pass `/dev/dri` through for GPU rendering, and use host
networking so multiplayer can reach the LAN.

```sh
docker build --target client -t genesis-client .

xhost +local:            # let local containers open windows on your display

docker run --rm -it \
  --network host \
  -e DISPLAY=$DISPLAY \
  -v /tmp/.X11-unix:/tmp/.X11-unix \
  --device /dev/dri \
  --security-opt label=disable \
  genesis-client ./build/genesis

xhost -local:            # take that permission back afterwards
```

Notes:

- **Podman** works the same way; replace `docker` with `podman`. In rootless mode,
  `--userns=keep-id` helps with X permissions.
- **SELinux:** `--security-opt label=disable` is only needed on SELinux systems such as
  Fedora, where SELinux otherwise blocks the container from using the X socket.
- **OpenGL errors:** if the window fails to open with an OpenGL error, add `libgl1-mesa-dri`
  to the `apt-get install` line of the `client` stage so the image has Mesa's GPU drivers.
- **Hosting from the game container:** the `client` stage only builds `genesis`, so
  **Host Server** can't find `genesis_server` inside it. Joining works. To host, either run
  the `server` image above, or change the client stage's last line to
  `RUN cmake --build build --target genesis genesis_server`.

### Building in Docker and copying the game out

The container doesn't have to run the game. You can use it only as a build environment, then
copy the finished binaries onto your own disk and run them like a normal program. You don't
need Conan or a new compiler installed on your machine.

```sh
docker build --target client -t genesis-client .

docker create --name genesis-build genesis-client     # a stopped container to copy from
mkdir -p dist
docker cp genesis-build:/app/build/genesis dist/
docker rm genesis-build

./dist/genesis
```

To get the server too, make the `client` stage build it (see above), then also run
`docker cp genesis-build:/app/build/genesis_server dist/` before `docker rm`.

With BuildKit you can skip the temporary container by adding a stage that holds only the
binaries:

```dockerfile
FROM scratch AS export
COPY --from=client /app/build/genesis /app/build/genesis_server /
```

```sh
docker build --target export --output type=local,dest=dist .
```
