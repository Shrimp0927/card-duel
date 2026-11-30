FROM ubuntu:26.04 AS base

ENV DEBIAN_FRONTEND=noninteractive

RUN apt-get update && apt-get install -y \
    build-essential \
    cmake \
    && rm -rf /var/lib/apt/lists/*

WORKDIR /app


FROM base AS server-build

COPY CMakeLists.txt /app
COPY cmake /app/cmake
COPY src /app/src
# Compiled into the binary (see CMakeLists.txt), so only the build stage needs it.
COPY data /app/data

RUN cmake -B build -DCMAKE_BUILD_TYPE=Release -DGENESIS_BUILD_CLIENT=OFF -DGENESIS_BUILD_TESTS=OFF
RUN cmake --build build --target genesis_server


FROM ubuntu:26.04 AS server

WORKDIR /app

COPY --from=server-build /app/build/genesis_server /usr/local/bin/genesis_server

CMD ["genesis_server"]


FROM base AS client

RUN apt-get update && apt-get install -y \
    git \
    python3-pip \
    pkg-config \
    && rm -rf /var/lib/apt/lists/*

RUN pip3 install --no-cache-dir conan --break-system-packages

COPY conanfile.py /app

RUN conan profile detect -f && conan install . --output-folder=build --build=missing -s build_type=Debug \
    -c tools.system.package_manager:mode=install

COPY . /app

RUN cmake -B build -DCMAKE_TOOLCHAIN_FILE=build/conan_toolchain.cmake -DCMAKE_BUILD_TYPE=Debug
RUN cmake --build build --target genesis
