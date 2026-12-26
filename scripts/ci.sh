#!/usr/bin/env sh
set -eu

npx biome check .
npx tsc -p jsconfig.json --noEmit
npm test
