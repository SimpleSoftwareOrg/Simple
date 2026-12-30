FROM factory-agent:3 AS agents

FROM factory-agent:2 AS tools
USER root
ARG SNAPSHOT=20261210T000000Z
RUN apt-get update -qq --snapshot "$SNAPSHOT" \
 && DEBIAN_FRONTEND=noninteractive apt-get install -y -qq --no-install-recommends --snapshot "$SNAPSHOT" bzip2=1.0.8-5.1ubuntu0.1
WORKDIR /build
COPY --from=tree .github/ci/debt-tools.sh .github/ci/
COPY --from=tree gate/toolchains/BUCK gate/toolchains/
COPY --from=tree gate/third_party/mbedtls/BUCK gate/third_party/mbedtls/
COPY --from=tree gate/tools/buck2.version gate/tools/
ARG GATE
RUN mkdir -p /opt/simple \
 && DEBT_GATE="$GATE" RUNNER_TEMP=/opt/simple GITHUB_ENV=/opt/simple/names bash .github/ci/debt-tools.sh \
 && { echo "$GATE"; cat .github/ci/debt-tools.sh gate/toolchains/BUCK gate/third_party/mbedtls/BUCK gate/tools/buck2.version; } | sha256sum | cut -c 1-64 > /opt/simple/made-from
RUN pin="$(tr -d '[:space:]' < gate/tools/buck2.version)" \
 && curl -q -fsSL --retry 3 --max-time 600 -o /build/buck2.zst \
      "https://github.com/SimpleSoftwareOrg/c-rigor-gate/releases/download/tools-buck2-$(echo "$pin" | cut -c 1-8)/buck2-x86_64-linux.zst" \
 && zstd -q -d /build/buck2.zst -o /opt/simple/buck2 \
 && echo "$pin  /opt/simple/buck2" | sha256sum --check --status \
 && chmod 755 /opt/simple/buck2

FROM factory-agent:2
USER root
ARG SNAPSHOT=20261210T000000Z
RUN apt-get update -qq --snapshot "$SNAPSHOT" \
 && DEBIAN_FRONTEND=noninteractive apt-get install -y -qq --no-install-recommends --allow-downgrades --snapshot "$SNAPSHOT" \
      xz-utils=5.6.1+really5.4.5-1ubuntu0.4 \
      lbzip2=2.5-2.3 \
      unzip=6.0-28ubuntu4.1 \
      zip=3.0-13ubuntu0.3 \
      libx11-6=2:1.8.7-1ubuntu0.1 \
      libx11-data=2:1.8.7-1ubuntu0.1 \
      libxcb1=1.15-1ubuntu2 \
      libxau6=1:1.0.9-1build6 \
      libxdmcp6=1:1.1.3-0ubuntu6 \
      libbsd0=0.12.1-1build1.1 \
      python3=3.12.3-0ubuntu2.1 \
      python3-minimal=3.12.3-0ubuntu2.1 \
      python3.12=3.12.3-1ubuntu0.18 \
      python3.12-minimal=3.12.3-1ubuntu0.18 \
      libpython3-stdlib=3.12.3-0ubuntu2.1 \
      libpython3.12-stdlib=3.12.3-1ubuntu0.18 \
      libpython3.12-minimal=3.12.3-1ubuntu0.18 \
      libexpat1=2.6.1-2ubuntu0.9 \
      media-types=10.1.0 \
      netbase=6.4 \
      tzdata=2026f-0ubuntu0.24.04.1 \
      readline-common=8.2-4build1 \
      libreadline8t64=8.2-4build1 \
      libsqlite3-0=3.45.1-1ubuntu2.12 \
      python3-yaml=6.0.1-2build2 \
      libyaml-0-2=0.2.5-1build1 \
      bzip2=1.0.8-5.1ubuntu0.1 \
 && rm -rf /var/lib/apt/lists/*
COPY --from=agents /usr/local/bin/opencode /usr/local/bin/agy /usr/local/bin/
COPY --from=tools /opt/simple/ /opt/simple/
COPY --chmod=755 b2 /usr/local/bin/b2
RUN ln -sf /opt/simple/buck2 /usr/local/bin/buck2
ENV BUCK2=gate/tools/buck2 \
    BUCK2_BIN=/opt/simple/buck2 \
    TEST_JOBS=2 \
    XZ_DEFAULTS=-T0 \
    RIGOR_GATE_DIR=/opt/simple/debt/gate \
    RIGOR_CLANG=/opt/simple/debt/llvm/bin/clang-19 \
    RIGOR_SYSROOT=/opt/simple/debt/sysroot \
    RIGOR_MBEDTLS=/opt/simple/debt/mbedtls
USER agent
