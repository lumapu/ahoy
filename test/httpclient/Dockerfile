FROM ubuntu:24.04

# Install build tools and dependencies
RUN apt-get update && apt-get install -y --no-install-recommends \
    build-essential \
    cmake \
    libgtest-dev \
    libgmock-dev \
    libmbedtls-dev \
    && rm -rf /var/lib/apt/lists/*

# Build and install GoogleTest (Ubuntu provides source, not binaries)
RUN cmake -B /tmp/gtest-build /usr/src/googletest \
 && cmake --build /tmp/gtest-build --parallel \
 && cmake --install /tmp/gtest-build

# Build context must be the library root (C:/Temp/HttpClient/):
#   docker build -f tests/Dockerfile -t httpclient-tests .
#   docker run --rm httpclient-tests
WORKDIR /workspace
COPY . .

RUN cmake -S test/httpclient -B test/httpclient/build -DCMAKE_BUILD_TYPE=Debug \
 && cmake --build test/httpclient/build --parallel

CMD ["ctest", "--test-dir", "test/httpclient/build", "--output-on-failure"]


# docker build -t httpclient -f test/httpclient/Dockerfile .
# docker run -it httpclient