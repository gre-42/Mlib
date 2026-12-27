# syntax=docker/dockerfile:1

# Base image with preinstalled cargo-chef (without apt-get)
FROM docker.io/lukemathwalker/cargo-chef:latest-rust-1 AS chef
WORKDIR /app

# Planner stage: Create the dependency recipe
FROM chef AS planner
COPY . .
RUN cargo chef prepare --recipe-path recipe.json

# Builder state: Build dependencies first, then the actual code
FROM chef AS builder
COPY --from=planner /app/recipe.json recipe.json

# Build only the dependencies (cached if Cargo.toml/Cargo.lock stay the same)
RUN --mount=type=cache,target=/usr/local/cargo/registry \
    --mount=type=cache,target=/usr/local/cargo/git \
    cargo chef cook --release --recipe-path recipe.json

COPY . .
RUN --mount=type=cache,target=/usr/local/cargo/registry \
    --mount=type=cache,target=/usr/local/cargo/git \
    cargo build --release

# Final, minimal runtime stage
FROM debian:bookworm-slim
WORKDIR /app
RUN apt-get update && apt-get install -y ca-certificates && rm -rf /var/lib/apt/lists/*
COPY --from=builder /app/target/release/webtransport_proxy /app/webtransport_proxy

EXPOSE 443/tcp
EXPOSE 443/udp

CMD ["./webtransport_proxy"]
