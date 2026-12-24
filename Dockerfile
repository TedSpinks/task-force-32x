# The build in a fixed environment. Players do not need it: they open the page of a release.
#   docker build --platform linux/amd64 -t task-force-32x .
#   docker run --rm --platform linux/amd64 -v "${PWD}/out:/out" task-force-32x
FROM --platform=linux/amd64 ubuntu:24.04@sha256:168a88cc61bdd95c8f871e3903d4e0a525e340c2b28a70dadd6d1503ecc7c391
ENV DEBIAN_FRONTEND=noninteractive
RUN apt-get update && apt-get -o Acquire::Retries=5 install -y --no-install-recommends gcc-m68k-linux-gnu gcc-sh-elf python3 nodejs \
    && rm -rf /var/lib/apt/lists/*
# stop if the compilers are not the ones the engine was made with
RUN m68k-linux-gnu-gcc --version | grep -q ' 13\.3\.' && m68k-linux-gnu-as --version | head -1 | grep -q ' 2.42' \
    && sh-elf-gcc --version | grep -q ' 13\.2\.' && sh-elf-as --version | head -1 | grep -q ' 2.40'
COPY . /src
ENTRYPOINT ["sh", "/src/build.sh", "/out"]
