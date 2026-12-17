FROM ubuntu:24.04

ENV DEBIAN_FRONTEND=noninteractive
ENV PATH="/opt/ncs/.venv/bin:/opt/venv/bin:${PATH}"

RUN apt-get update && apt-get install -y --no-install-recommends \
    ca-certificates \
    ccache \
    cmake \
    curl \
    device-tree-compiler \
    dfu-util \
    file \
    g++ \
    g++-multilib \
    gcc \
    gcc-multilib \
    git \
    gperf \
    libmagic1 \
    libsdl2-dev \
    make \
    ninja-build \
    python3-dev \
    python3-pip \
    python3-setuptools \
    python3-venv \
    python3-wheel \
    wget \
    xz-utils \
    && rm -rf /var/lib/apt/lists/*

RUN python3 -m venv /opt/venv \
    && pip install --no-cache-dir --upgrade pip \
    && pip install --no-cache-dir west

ENV ZEPHYR_BASE=/opt/ncs/zephyr
ENV ZEPHYR_SDK_INSTALL_DIR=/opt/ncs/zephyr-sdk

WORKDIR /workspace/app
