FROM debian:bookworm-slim AS build

ENV DEBIAN_FRONTEND=noninteractive \
    VCPKG_ROOT=/opt/vcpkg \
    VCPKG_FORCE_SYSTEM_BINARIES=1

ARG VCPKG_REF=22471adf13b9a28cf7f8814ddb137c16684c6cce

RUN apt-get update \
    && apt-get install -y --no-install-recommends \
        build-essential \
        bison \
        ca-certificates \
        cmake \
        curl \
        flex \
        g++ \
        git \
        libpq-dev \
        libssl-dev \
        ninja-build \
        perl \
        pkg-config \
        python3 \
        tar \
        unzip \
        zip \
    && rm -rf /var/lib/apt/lists/*

RUN git init "$VCPKG_ROOT" \
    && git -C "$VCPKG_ROOT" remote add origin https://github.com/microsoft/vcpkg.git \
    && git -C "$VCPKG_ROOT" fetch --depth 1 origin "$VCPKG_REF" \
    && git -C "$VCPKG_ROOT" checkout --detach FETCH_HEAD \
    && "$VCPKG_ROOT/bootstrap-vcpkg.sh" -disableMetrics

WORKDIR /src
COPY backend/ /src/backend/

RUN if cmake -S /src/backend -B /src/backend/build \
        -G Ninja \
        -DCMAKE_MAKE_PROGRAM=/usr/bin/ninja \
        -DCMAKE_C_COMPILER=/usr/bin/gcc \
        -DCMAKE_CXX_COMPILER=/usr/bin/g++ \
        -DCMAKE_BUILD_TYPE=Release \
        -DCMAKE_TOOLCHAIN_FILE="$VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake" \
        -DVCPKG_MANIFEST_MODE=ON; then \
        :; \
    else \
        configure_status=$?; \
        log=/src/backend/build/vcpkg-manifest-install.log; \
        echo "CMake configuration failed with exit code $configure_status."; \
        if [ -f "$log" ]; then \
            echo "--- Final 300 lines of $log ---"; \
            tail -n 300 "$log"; \
            echo "--- First ERROR and surrounding context ---"; \
            if ! grep -ni -m 1 -C 8 -E '(^|[[:space:]])(CMake[[:space:]]+)?error([[:space:]]*:|[[:space:]]+at([[:space:]]|$))' "$log"; then \
                echo "No ERROR marker found in $log."; \
            fi; \
            echo "--- vcpkg port failure markers ---"; \
            if ! grep -niE 'error:[[:space:]]+building[[:space:]]+[^[:space:]]+|building[[:space:]]+[^[:space:]]+[[:space:]]+failed|BUILD_FAILED' "$log"; then \
                echo "No explicit failing vcpkg port marker found in $log."; \
            fi; \
        else \
            echo "Manifest log not found at $log."; \
        fi; \
        exit "$configure_status"; \
    fi \
    && cmake --build /src/backend/build --target hotel_api_server --parallel

FROM debian:bookworm-slim AS runtime

ENV HOTEL_API_ADDRESS=0.0.0.0
WORKDIR /app

RUN apt-get update \
    && apt-get install -y --no-install-recommends \
        ca-certificates \
        libpq5 \
        libssl3 \
    && rm -rf /var/lib/apt/lists/* \
    && groupadd --system app \
    && useradd --system --gid app --home-dir /app app

COPY --from=build /src/backend/build/hotel_api_server /app/hotel_api_server
COPY --from=build /src/backend/build/vcpkg_installed/x64-linux/lib/ /usr/local/lib/
RUN ldconfig

USER app
EXPOSE 10000
CMD ["/app/hotel_api_server"]
