set -e
d=$1; b=/tmp/b_$(basename $d)
rm -rf $b; mkdir -p $b; cd $b
qmake /src/validation/blind_diagnosis/$d/ctest101.pro >/dev/null 2>&1 || qmake /src/validation/blind_diagnosis/$d/ctest101.pro
make -j8 2>&1 | tail -3
cp digital_cluster /out/bin_$(basename $d)
