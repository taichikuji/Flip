#!/bin/sh
# flip-title: Hello Folder
# flip-description: Reads a file from its own folder
# flip-icon: tool

# Flip starts folder apps here, so relative paths work without hardcoding the SD mount.
if [ ! -r message.txt ]; then
    printf '%s\n' 'message.txt is missing. Copy the whole app folder.' >&2
    exit 1
fi
cat message.txt
