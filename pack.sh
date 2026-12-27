#!/bin/bash
set -euo pipefail

PROJECT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
cd "$PROJECT_DIR"

echo '编译插件'
xmake build -y words_plugin

PACKAGE_STAGE="$(mktemp -d "$PROJECT_DIR/.words-package.XXXXXX")"
trap 'rm -rf -- "$PACKAGE_STAGE"' EXIT
mkdir "$PACKAGE_STAGE/words_plugin"
cp build/linux/arm64-v8a/release/libwords_plugin.so \
    metadata.json icon.png "$PACKAGE_STAGE/words_plugin/"
cp -R qml dicts "$PACKAGE_STAGE/words_plugin/"

(
    cd "$PACKAGE_STAGE"
    zip -r words_plugin.zip words_plugin
)
mv "$PACKAGE_STAGE/words_plugin.zip" "$PROJECT_DIR/words_plugin.zip"
echo '打包完成'
