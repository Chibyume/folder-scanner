#!/bin/bash
# Builds testdata/ with known answers. Run as a normal user (not root).
rm -rf testdata && mkdir -p testdata/{alpha/sub,beta/sub,gamma,empty}
echo "operating systems use threads" > testdata/alpha/a.txt
echo "mutex and condition variable"  > testdata/alpha/sub/b.txt
cp -r testdata/alpha/. testdata/beta/          # beta = duplicate folder of alpha
echo "operating systems use threads" > testdata/gamma/copy.txt   # duplicate file
echo "unique text only here"         > testdata/gamma/c.txt
echo "not a text file"               > testdata/gamma/image.png   # skipped
echo "secret" > testdata/gamma/locked.txt && chmod 000 testdata/gamma/locked.txt  # failed
ln -s ../ testdata/gamma/loop                  # symlink, must be skipped
echo "testdata/ ready"