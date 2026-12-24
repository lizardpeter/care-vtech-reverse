#!/bin/sh
# The web version, in dist/web: any plain file server can host it. It holds no
# cartridge data; the page asks the player for the file.
#   cargo install wasm-bindgen-cli --version 0.2.130   (the version in Cargo.lock)
set -e
cd "$(dirname "$0")"
cargo build --release -p care-client --lib --target wasm32-unknown-unknown
rm -rf dist/web
wasm-bindgen --target web --no-typescript --remove-name-section --out-dir dist/web target/wasm32-unknown-unknown/release/care_client.wasm
if command -v wasm-opt >/dev/null; then wasm-opt -O2 --enable-bulk-memory --enable-bulk-memory-opt --enable-nontrapping-float-to-int --enable-sign-ext --enable-mutable-globals --enable-reference-types --enable-multivalue --enable-call-indirect-overlong -o dist/web/care_client_bg.wasm dist/web/care_client_bg.wasm; fi
cp crates/client/web/page.js dist/web/
# Each build in a folder of its own, so that a browser never mixes two of them.
build=$(cat dist/web/* | sha256sum | cut -c1-12)
mkdir "dist/web/$build"
mv dist/web/*.* "dist/web/$build/"
sed "s#from \"\./#from \"./$build/#" crates/client/web/index.html > dist/web/index.html
ls -l dist/web "dist/web/$build"
