# Beholderen som testene og pakkene kjøres i. Den lages av gi-ut.sh, og på nytt når denne filen eller oppsett.sh endres.
FROM ubuntu:24.04
ENV DEBIAN_FRONTEND=noninteractive PIP_BREAK_SYSTEM_PACKAGES=1 LANG=C.UTF-8
COPY oppsett.sh /oppsett.sh
RUN bash /oppsett.sh && rm -rf /root/.local /var/lib/apt/lists/*
# for alle brukere, fordi beholderen kjøres som Daniel og ikke som root
RUN python3 -m pip install --no-cache-dir ziglang==0.17.1 && python3 -m ziglang version \
 && curl -fL -o /usr/local/bin/appimagetool https://github.com/AppImage/appimagetool/releases/download/continuous/appimagetool-x86_64.AppImage \
 && chmod +x /usr/local/bin/appimagetool \
 && mkdir -p /tmp/.X11-unix && chmod 1777 /tmp/.X11-unix
