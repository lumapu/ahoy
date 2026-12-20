#!/bin/bash

#docker pull espressif/idf:latest

if [ -z "$1" ]; then
  echo "argument has to be the directory which contains the coredump and elf"
  exit 1
fi

FOLDER="$1"

if [ ! -d "$FOLDER" ]; then
  echo "directory does not exist: $FOLDER"
  exit 1
fi

docker run --rm -v "$(realpath "$FOLDER")":/workspace -w /workspace espressif/idf:latest bash -c '
  ELF_FILE=$(find . -maxdepth 1 -type f -name "*.elf")

  if [ -z "$ELF_FILE" ]; then
    echo "no elf file in directory present"
    exit 1
  fi

  for BIN_FILE in *.bin; do
    if [ -f "$BIN_FILE" ]; then
      echo "decode $BIN_FILE..."
      OUTPUT_FILE="${BIN_FILE%.bin}.txt"
      espcoredump.py info_corefile -c "$BIN_FILE" "$ELF_FILE" > "$OUTPUT_FILE"
    else
      echo "no coredumps found (*.bin)"
      exit 1
    fi
  done
'
