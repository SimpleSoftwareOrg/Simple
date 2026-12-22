FROM factory-agent:3
USER root
COPY --chmod=755 factory-agent factory-harvest factory-log /usr/local/bin/
COPY --chmod=644 opencode.json /etc/factory/opencode.json
COPY --chmod=755 factory-chrome /opt/google/chrome/factory-chrome
ENV CHROME=/opt/google/chrome/factory-chrome
USER agent
WORKDIR /work/repo
