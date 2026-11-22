#!/bin/bash
# Build the diagnostic MIDlet (preverified, MIDP 1.0 / CLDC 1.0).
set -e
cd "$(dirname "$0")"

NAME=${1:-DIAG}
ECJ=$(find "$HOME/.m2/repository/org/eclipse/jdt/ecj" -name 'ecj-*.jar' 2>/dev/null | head -1)
PG=$(find "$HOME/.m2/repository/net/sf/proguard/proguard-base" -name 'proguard-base-6.2.2.jar' 2>/dev/null | head -1)
RTJAR=$(ls /usr/lib/jvm/openjdk8/jre/lib/rt.jar 2>/dev/null || true)

rm -rf build/diag-classes build/diag-pv build/diag-stubs
mkdir -p build/diag-classes build/diag-pv build/diag-stubs

java -jar "$ECJ" -source 1.4 -target 1.4 -nowarn -d build/diag-classes \
     $(find stubs -name '*.java') $(find src -name '*.java' ! -name 'Hello*.java') diag/*.java
java -jar "$ECJ" -source 1.4 -target 1.4 -nowarn -d build/diag-stubs \
     $(find stubs -name '*.java')
jar cf build/diag-stubs.jar -C build/diag-stubs .

java -jar "$PG" \
    -injars build/diag-classes \
    -outjars build/diag-pv.jar \
    -libraryjars "$RTJAR" \
    -libraryjars build/diag-stubs.jar \
    -microedition -dontshrink -dontoptimize -dontobfuscate -dontwarn -target 1.1
( cd build/diag-pv && unzip -oq ../diag-pv.jar )
rm -rf build/diag-pv/javax

cat > build/diag-manifest.mf <<'EOF'
Manifest-Version: 1.0
MIDlet-Name: Voder Diag
MIDlet-Version: 1.0
MIDlet-Vendor: Voder Project
MIDlet-1: Diag,,DiagMidlet
MicroEdition-Configuration: CLDC-1.0
MicroEdition-Profile: MIDP-2.0
EOF

rm -f build/$NAME.JAR build/$NAME.jad
jar cfm build/$NAME.JAR build/diag-manifest.mf -C build/diag-pv .
SIZE=$(stat -c%s build/$NAME.JAR)
cat > build/$NAME.jad <<EOF
MIDlet-Name: Voder Diag
MIDlet-Version: 1.0
MIDlet-Vendor: Voder Project
MIDlet-Jar-URL: $NAME.JAR
MIDlet-Jar-Size: $SIZE
MIDlet-1: Diag,,DiagMidlet
MicroEdition-Configuration: CLDC-1.0
MicroEdition-Profile: MIDP-2.0
EOF
echo "Built build/$NAME.JAR ($SIZE bytes) + build/$NAME.jad"
