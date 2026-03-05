# Use a lightweight Debian base
FROM debian:bullseye-slim

# Install dependencies
# - wget: to download Open Watcom
# - xz-utils: to extract the snapshot
# - make: standard build tool
# - dosbox: for running tests/emulation
# - file: useful utility
RUN apt-get update && apt-get install -y \
    wget \
    xz-utils \
    make \
    dosbox \
    file \
    && rm -rf /var/lib/apt/lists/*

# Install Open Watcom v2
# Using the 2026-02-02 Build snapshot
ENV WATCOM_URL=https://github.com/open-watcom/open-watcom-v2/releases/download/2026-02-02-Build/ow-snapshot.tar.xz
ENV WATCOM=/opt/watcom

RUN mkdir -p $WATCOM && \
    wget -O /tmp/ow-snapshot.tar.xz $WATCOM_URL && \
    tar -xJf /tmp/ow-snapshot.tar.xz -C $WATCOM && \
    rm /tmp/ow-snapshot.tar.xz

# Set environment variables for Open Watcom
# Assuming the snapshot extracts directly into $WATCOM or a subdirectory. 
# Usually ow-snapshot has a structure like `binl64`, `h`, `lib386`, etc. at the top level or under a folder.
# We might need to adjust if it has a top-level dir. 
# But for now, we assume standard structure.

ENV PATH=$WATCOM/binl64:$WATCOM/binl:$PATH
ENV EDPATH=$WATCOM/eddat
ENV WIPFC=$WATCOM/wipfc
ENV INCLUDE=$WATCOM/h

# Create a working directory
WORKDIR /app

# Copy the project files
COPY . .

# Make scripts executable
RUN chmod +x scripts/*.sh

# Default command to build the project
CMD ["./scripts/build-f99.sh"]
