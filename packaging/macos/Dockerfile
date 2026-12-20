FROM stateoftheartio/qt6:6.8-macos-aqt
USER root
RUN apt-get update && apt-get install -y --no-install-recommends \
    ca-certificates curl zip \
    && rm -rf /var/lib/apt/lists/*
# rcodesign adds an ad-hoc signature to the universal app bundle on Linux.
RUN mkdir -p /opt/signing && \
    curl -fL --retry 3 \
        https://github.com/indygreg/apple-platform-rs/releases/download/apple-codesign%2F0.29.0/apple-codesign-0.29.0-x86_64-unknown-linux-musl.tar.gz \
        -o /tmp/rcodesign.tar.gz && \
    echo "dbe85cedd8ee4217b64e9a0e4c2aef92ab8bcaaa41f20bde99781ff02e600002  /tmp/rcodesign.tar.gz" | sha256sum -c - && \
    tar -xzf /tmp/rcodesign.tar.gz -C /opt/signing --strip-components=1 && \
    rm /tmp/rcodesign.tar.gz
ENV PATH=/opt/signing:$PATH
USER user
