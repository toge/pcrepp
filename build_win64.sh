#! /bin/sh

# 互換用エイリアス: build_mingw.sh に出力ディレクトリ build_win64 を指定して委譲する
exec "$(dirname "$0")/build_mingw.sh" build_win64
