# Shared TULPAR development toolchain (RSD v1.1 Section 2.3).
# docker build -t tulpar-dev docker/
FROM ubuntu:24.04

ARG BUILD_JOBS=2
ENV CC=gcc-13 CXX=g++-13 NS3_SOURCE_DIR=/opt/ns-3.49

RUN apt-get update \
 && DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends \
      build-essential gcc-13 g++-13 cmake ninja-build git ca-certificates curl xz-utils \
      python3 python3-pandas python3-scipy python3-statsmodels \
 && rm -rf /var/lib/apt/lists/*

RUN git clone --depth 1 --branch ns-3.49 https://github.com/nsnam/ns-3-dev-git.git "$NS3_SOURCE_DIR" \
 && test "$(git -C "$NS3_SOURCE_DIR" rev-parse HEAD)" = 418210e8914e9f6bcb5cddbcc94a2cecb7853b68 \
 && rm -rf "$NS3_SOURCE_DIR/.git" \
 && cmake -S "$NS3_SOURCE_DIR" -B /tmp/ns3-smoke -G Ninja \
      -DNS3_EXAMPLES=ON -DNS3_ENABLED_MODULES=core -DNS3_OUTPUT_DIRECTORY=/tmp/ns3-smoke-out \
 && cmake --build /tmp/ns3-smoke --parallel "$BUILD_JOBS" --target hello-simulator \
 && smoke="$(find /tmp/ns3-smoke-out -type f -name 'ns3.49-hello-simulator*' -print -quit)" \
 && test -n "$smoke" && "$smoke" \
 && rm -rf /tmp/ns3-smoke /tmp/ns3-smoke-out

# Botan 3.13.0 is vendored with the crypto target (docs/design/crypto.md, Section 5.1);
# the image installs no system Botan.
RUN python3 -c 'import pandas, scipy, statsmodels'
WORKDIR /work
