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
        nested_build_dir=/src/backend/build/vcpkg_installed/vcpkg/blds/libpqxx/x64-linux-dbg; \
        if [ -d "$nested_build_dir" ]; then \
            echo "--- Nested libpqxx debug build directory: $nested_build_dir ---"; \
            find "$nested_build_dir" -maxdepth 2 -print; \
        else \
            echo "Nested libpqxx debug build directory not found: $nested_build_dir."; \
        fi; \
        print_libpqxx_log() { \
            diagnostic_log=$1; \
            echo "--- Final 250 lines of $diagnostic_log ---"; \
            tail -n 250 "$diagnostic_log"; \
            echo "--- Compiler/linker/header errors in $diagnostic_log ---"; \
            if ! grep -ni -C 3 -E 'error:|error at|undefined reference|fatal error|no such file|cannot find|not found|missing .*([.]h|header)' "$diagnostic_log"; then \
                echo "No matching compiler, linker, or missing-header diagnostics found."; \
            fi; \
        }; \
        libpqxx_log_dir=/opt/vcpkg/buildtrees/libpqxx; \
        if [ -d "$libpqxx_log_dir" ]; then \
            found_libpqxx_logs=0; \
            for diagnostic_log in "$libpqxx_log_dir"/*x64-linux-dbg*.log; do \
                if [ -f "$diagnostic_log" ]; then \
                    found_libpqxx_logs=1; \
                    print_libpqxx_log "$diagnostic_log"; \
                fi; \
            done; \
            if [ "$found_libpqxx_logs" -eq 0 ]; then \
                echo "No x64-linux-dbg log files found under $libpqxx_log_dir."; \
            fi; \
        else \
            echo "libpqxx vcpkg buildtree not found: $libpqxx_log_dir."; \
        fi; \
        if [ -d "$nested_build_dir" ]; then \
            find "$nested_build_dir" -type f \( -name CMakeConfigureLog.yaml -o -name CMakeError.log -o -name CMakeOutput.log \) -print | while IFS= read -r diagnostic_log; do \
                print_libpqxx_log "$diagnostic_log"; \
            done; \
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
