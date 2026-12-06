FROM ubuntu:24.04

ARG LIBDRAGON_COMMIT=39d0d6096130836a65710da6730290701d060272
ARG TOOLCHAIN_SHA256=fac8e6572493a66468b7d45df41b042f90b1a630ec96aa218bd5fb1f320a0a4d
ARG TOOLCHAIN_URL=https://github.com/DragonMinded/libdragon/releases/download/toolchain-continuous-prerelease/gcc-toolchain-mips64-x86_64.deb

ENV DEBIAN_FRONTEND=noninteractive
ENV N64_INST=/opt/libdragon

RUN apt-get update && apt-get install -y --no-install-recommends \
        build-essential git ca-certificates curl file make cmake python3 sudo \
    && rm -rf /var/lib/apt/lists/*

RUN curl -fsSL -o /tmp/toolchain.deb "$TOOLCHAIN_URL" \
    && echo "$TOOLCHAIN_SHA256  /tmp/toolchain.deb" | sha256sum -c - \
    && apt-get install -y /tmp/toolchain.deb \
    && rm /tmp/toolchain.deb

RUN git clone https://github.com/DragonMinded/libdragon.git /opt/libdragon-src \
    && git -C /opt/libdragon-src checkout "$LIBDRAGON_COMMIT" \
    && cd /opt/libdragon-src \
    && ./build.sh --no-examples \
    && rm -rf /opt/libdragon-src

WORKDIR /work
CMD ["make"]
