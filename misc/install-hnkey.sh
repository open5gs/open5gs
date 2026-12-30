#!/bin/sh

# Create the home network private keys of udm.yaml in the given directory.
# Existing keys are never changed.
#
# The keys in configs/open5gs/hnet are public and only for tests.
# An installation must not use them.

if [ 1 -ne $# ]
then
    echo You must specify output directory : ./install-hnkey.sh /etc/open5gs/hnet
    exit 1
fi

# Do not put keys into a package. All installations would share them.
if [ -n "$DESTDIR" ]
then
    exit 0
fi

# create_key <file> <openssl arguments>
create_key()
{
    file=$1
    shift

    if [ -e "$file" ]
    then
        return
    fi

    if openssl "$@" -out "$file.new" && [ -s "$file.new" ]
    then
        mv "$file.new" "$file"
    else
        rm -f "$file.new"
        echo "WARNING: $file was not created. See udm.yaml." >&2
    fi
}

for i in 1 3 5; do
    create_key "$1/curve25519-$i.key" genpkey -algorithm X25519
done

for i in 2 4 6; do
    create_key "$1/secp256r1-$i.key" ecparam -name prime256v1 -genkey
done
