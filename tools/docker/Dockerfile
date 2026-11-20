# x86_64 Linux environment for the QNX SDP 8.0 host tools.
# The SDP itself is NOT part of this image: it is mounted from the host at run time
# (see tools/sdp-shell.sh), so the image contains no QNX software.
FROM --platform=linux/amd64 ubuntu:24.04

ENV DEBIAN_FRONTEND=noninteractive
RUN apt-get update && apt-get install -y --no-install-recommends \
        bash ca-certificates file make python3 python3-pip xz-utils zstd \
        fdisk dosfstools e2fsprogs mtools openssh-client rsync less \
    && rm -rf /var/lib/apt/lists/*

ARG USER_ID=501
ARG GROUP_ID=20
RUN useradd -m -u ${USER_ID} -g ${GROUP_ID} -s /bin/bash dev || true
USER dev
WORKDIR /work
