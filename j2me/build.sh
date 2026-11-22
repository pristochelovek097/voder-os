#!/bin/bash
# Build Voder OS Mini for Java ME feature phones (MIDP 1.0 / CLDC 1.0).
#
# Old CLDC VMs (Samsung C-series) require classes to be PREVERIFIED:
#   * class file version 45.3 (Java 1.1)
#   * StackMap attribute (ProGuard -microedition adds it)
#   * no '$' in class names -> all classes are top level
#   * only StringBuffer, only MIDP 1.0 APIs
set -e
cd "$(dirname "$0")"

NAME=${1:-VODER5}
ECJ=$(find "$HOME/.m2/repository/org/eclipse/jdt/ecj" -name 'ecj-*.jar' 2>/dev/null | head -1)
PG=$(find "$HOME/.m2/repository/net/sf/proguard/proguard-base" -name 'proguard-base-6.2.2.jar' 2>/dev/null | head -1)
RTJAR=$(ls /usr/lib/jvm/openjdk8/jre/lib/rt.jar 2>/dev/null || true)

if [ -z "$ECJ" ]; then
    echo "ECJ not found; run: mvn dependency:get -Dartifact=org.eclipse.jdt:ecj:3.26.0" >&2
    exit 1
fi

rm -rf build/classes build/stubclasses build/pvclasses
mkdir -p build/classes build/stubclasses build/pvclasses

java -jar "$ECJ" -source 1.4 -target 1.4 -nowarn -d build/classes \
     $(find stubs -name '*.java') $(find src -name '*.java' ! -name 'Hello*.java')

PKG=build/classes
if [ -n "$PG" ] && [ -n "$RTJAR" ]; then
    # Library jar with the MIDP API signatures used by the code.
    java -jar "$ECJ" -source 1.4 -target 1.4 -nowarn -d build/stubclasses \
         $(find stubs -name '*.java')
    jar cf build/stubs.jar -C build/stubclasses .
    rm -f build/preverified.jar
    java -jar "$PG" \
        -injars build/classes \
        -outjars build/preverified.jar \
        -libraryjars "$RTJAR" \
        -libraryjars build/stubs.jar \
        -microedition -dontshrink -dontoptimize -dontobfuscate -dontwarn -target 1.1
    ( cd build/pvclasses && unzip -oq ../preverified.jar )
    PKG=build/pvclasses
else
    echo "WARNING: ProGuard/rt.jar missing, classes are NOT preverified" >&2
fi

# Never ship the compile-time javax.microedition stubs.
rm -rf "$PKG/javax"

cat > build/manifest.mf <<'EOF'
Manifest-Version: 1.0
MIDlet-Name: Voder OS Mini
MIDlet-Version: 1.0
MIDlet-Vendor: Voder Project
MIDlet-1: Voder,,VoderMidlet
MicroEdition-Configuration: CLDC-1.0
MicroEdition-Profile: MIDP-2.0
EOF

rm -f build/$NAME.JAR build/$NAME.jad
jar cfm build/$NAME.JAR build/manifest.mf -C "$PKG" .

SIZE=$(stat -c%s build/$NAME.JAR)

cat > build/$NAME.jad <<EOF
MIDlet-Name: Voder OS Mini
MIDlet-Version: 1.0
MIDlet-Vendor: Voder Project
MIDlet-Jar-URL: $NAME.JAR
MIDlet-Jar-Size: $SIZE
MIDlet-1: Voder,,VoderMidlet
MicroEdition-Configuration: CLDC-1.0
MicroEdition-Profile: MIDP-2.0
EOF

echo "Built build/$NAME.JAR ($SIZE bytes) + build/$NAME.jad"
