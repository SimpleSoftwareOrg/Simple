ARG BASE=factory-agent:3
FROM $BASE
USER root
COPY --chmod=755 factory-agent factory-downloads factory-harvest factory-life factory-log /usr/local/bin/
COPY --chmod=644 opencode.json agy.json claude.json /etc/factory/
COPY --chmod=755 factory-chrome /opt/google/chrome/factory-chrome
ENV CHROME=/opt/google/chrome/factory-chrome
ENV FACTORY_OPENCODE_VERSION=2.2.0
ENV FACTORY_AGY_VERSION=1.6.1
ENV FACTORY_CLAUDE_VERSION=2.1.358
ENV FACTORY_CLAUDE_SHA256=b4867406bbf4053e627d466a46dde08b509962e4f0cd240deefc08ed440617d5
COPY --from=claude --chmod=755 claude /usr/local/bin/claude
RUN echo "$FACTORY_CLAUDE_SHA256  /usr/local/bin/claude" | sha256sum --check --status
USER agent
WORKDIR /work/repo
