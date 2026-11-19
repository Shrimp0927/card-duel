FROM ubuntu:26.04

ENV DEBIAN_FRONTEND=noninteractive

RUN apt-get update && apt-get install -y \
    build-essential \
    cmake \
    git \
    python3-pip \
    pkg-config \
    && rm -rf /var/lib/apt/lists/*

RUN pip3 install --no-cache-dir conan --break-system-packages

WORKDIR /app

COPY conanfile.py /app

RUN conan profile detect -f && conan install . --output-folder=build --build=missing -s build_type=Debug \
    -c tools.system.package_manager:mode=install

COPY . /app

RUN cmake -B build  -DCMAKE_TOOLCHAIN_FILE=build/conan_toolchain.cmake -DCMAKE_BUILD_TYPE=Debug
RUN cmake --build build --config Debug
