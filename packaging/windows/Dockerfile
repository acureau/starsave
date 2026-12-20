FROM stateoftheartio/qt6:6.5-mingw-aqt
USER root
RUN apt-get update && apt-get install -y --no-install-recommends \
    binutils python3 zip \
    && rm -rf /var/lib/apt/lists/*
USER user
