#!/bin/bash
# Build the tiny diagnostic MIDlet (Hello Midlet 3) as HELLO.JAR/HELLO.jad.
set -e
cd "$(dirname "$0")"

NAME=${1:-HELLO}
ECJ=$(find "$HOME/.m2/repository/org/eclipse/jdt/ecj" -name 'ecj-*.jar' 2>/dev/null | head -1)

rm -rf build/$NAME-classes
mkdir -p build/$NAME-classes
java -jar "$ECJ" -source 1.4 -target 1.4 -nowarn -d build/$NAME-classes \
     $(find stubs -name '*.java') hello/HelloMidlet3.java hello/HelloCanvas.java

python3 - "$NAME" <<'PY'
import sys, glob, struct
for path in glob.glob('build/%s-classes/**/*.class' % sys.argv[1], recursive=True):
    with open(path, 'rb') as f:
        data = bytearray(f.read())
    data[4:8] = struct.pack('>HH', 3, 45)
    with open(path, 'wb') as f:
        f.write(data)
PY
rm -rf build/$NAME-classes/javax

cat > build/$NAME-manifest.mf <<'EOF'
Manifest-Version: 1.0
MIDlet-Name: Hello Voder
MIDlet-Version: 1.0
MIDlet-Vendor: Voder Project
MIDlet-1: Hello,,HelloMidlet3
MicroEdition-Configuration: CLDC-1.0
MicroEdition-Profile: MIDP-2.0
EOF

rm -f build/$NAME.JAR build/$NAME.jad
jar cfm build/$NAME.JAR build/$NAME-manifest.mf -C build/$NAME-classes .
SIZE=$(stat -c%s build/$NAME.JAR)
cat > build/$NAME.jad <<EOF
MIDlet-Name: Hello Voder
MIDlet-Version: 1.0
MIDlet-Vendor: Voder Project
MIDlet-Jar-URL: $NAME.JAR
MIDlet-Jar-Size: $SIZE
MIDlet-1: Hello,,HelloMidlet3
MicroEdition-Configuration: CLDC-1.0
MicroEdition-Profile: MIDP-2.0
EOF
echo "Built build/$NAME.JAR ($SIZE bytes) + build/$NAME.jad"
