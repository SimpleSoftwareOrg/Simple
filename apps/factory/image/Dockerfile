FROM factory-agent:3
USER root
COPY --chmod=755 factory-agent factory-harvest factory-log /usr/local/bin/
COPY --chmod=644 opencode.json /etc/factory/opencode.json
USER agent
WORKDIR /work/repo
