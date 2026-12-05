#!/usr/bin/env bash
set -e

REPO="The-Blob-Studios/muonic-gecko"
DEST_DIR="vendor/gecko"

if [ -d "$DEST_DIR/bin" ]; then
  echo "Gecko runtime already exists in $DEST_DIR"
  exit 0
fi

echo "Fetching latest Gecko runtime release from $REPO..."
mkdir -p "$DEST_DIR"

DOWNLOAD_URL=$(curl -s "https://api.github.com/repos/The-Blob-Studios/muonic-gecko/releases/latest" \
  | grep "browser_download_url.*muonic-gecko-linux-x64.tar.gz" \
  | cut -d '"' -f 4)

if [ -z "$DOWNLOAD_URL" ]; then
  echo "Error: Could not find release asset in $REPO"
  exit 1
fi

echo "Downloading $DOWNLOAD_URL..."
curl -sL "$DOWNLOAD_URL" -o /tmp/muonic-gecko.tar.gz

echo "Extracting to $DEST_DIR..."
tar -xzf /tmp/muonic-gecko.tar.gz --strip-components=1 -C "$DEST_DIR"
rm -f /tmp/muonic-gecko.tar.gz

echo "Gecko runtime ready at $DEST_DIR!"
