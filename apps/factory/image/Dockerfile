FROM factory-agent:3
USER root
COPY --chmod=755 factory-agent factory-harvest factory-log /usr/local/bin/
COPY --chmod=644 opencode.json agy.json /etc/factory/
COPY --chmod=755 factory-chrome /opt/google/chrome/factory-chrome
ENV CHROME=/opt/google/chrome/factory-chrome
ENV FACTORY_OPENCODE_VERSION=2.2.0
USER agent
WORKDIR /work/repo
