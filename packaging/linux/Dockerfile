FROM ubuntu:22.04
ARG DEBIAN_FRONTEND=noninteractive
RUN apt-get update && apt-get install -y --no-install-recommends \
    build-essential cmake ninja-build qt6-base-dev qt6-base-dev-tools \
    qt6-wayland qt6-wayland-dev nlohmann-json3-dev \
    ca-certificates curl file patchelf desktop-file-utils libfuse2 zip squashfs-tools \
    && rm -rf /var/lib/apt/lists/*
RUN mkdir -p /opt/appimage-tools && \
    curl -fL --retry 3 https://github.com/linuxdeploy/linuxdeploy/releases/download/continuous/linuxdeploy-x86_64.AppImage -o /opt/appimage-tools/linuxdeploy-x86_64.AppImage && \
    curl -fL --retry 3 https://github.com/linuxdeploy/linuxdeploy-plugin-qt/releases/download/continuous/linuxdeploy-plugin-qt-x86_64.AppImage -o /opt/appimage-tools/linuxdeploy-plugin-qt-x86_64.AppImage && \
    chmod +x /opt/appimage-tools/*.AppImage
ENV PATH=/opt/appimage-tools:${PATH}
ENV APPIMAGE_EXTRACT_AND_RUN=1
RUN apt-get update && apt-get install -y --no-install-recommends \
    libgl-dev libglx-dev libegl-dev libvulkan-dev && rm -rf /var/lib/apt/lists/*
