# Verifica nativa dell'INSERT V3 senza chiave

Quattro coppie alternate per dimensione. Ogni esecuzione usa una copia esatta
dello stesso file creato dalla versione 63c8411. Una tabella ROW contiene otto
colonne BIGINT NOT NULL. Un processo apre il database, esegue due INSERT con
parametri e chiude. La verifica successiva riapre la copia in un altro processo
e confronta conteggio, ordine e ogni cella tipizzata con un oracolo deterministico.

| Righe iniziali | Versione | Apertura ms | Primo INSERT ms | Secondo INSERT ms | Processo ms | Picco RSS MiB |
| ---: | --- | ---: | ---: | ---: | ---: | ---: |
| 10.000 | 63c8411 | 4,890 | 19,883 | 17,456 | 52,525 | 8,25 |
| 10.000 | Candidata | 4,860 | 18,847 | 14,945 | 51,432 | 6,56 |
| 100.000 | 63c8411 | 4,744 | 77,926 | 65,985 | 161,321 | 16,59 |
| 100.000 | Candidata | 4,111 | 42,301 | 14,455 | 72,483 | 6,59 |

I valori sono mediane di quattro osservazioni. Il probe misura apertura e
chiamate SQL con un orologio monotono. Il runner misura la durata del processo
e registra anche real di /usr/bin/time -lp. Il picco RSS appartiene al processo
di apertura e scrittura. File e WAL sono copiati e verificati prima di ogni
avvio. Il filesystem mantiene la normale politica di cache del sistema.

Tutti i 16 risultati riaperti corrispondono all'oracolo. Le tabelle da 10.002
e 100.002 righe hanno rispettivamente digest 138245eef531a803 e
a34745d4493765fc. Il runner controlla anche il digest con una seconda
implementazione in Python.

## Riproduzione

Eseguire da un checkout che contiene la candidata. Costruire e congelare prima
le quattro librerie Release candidate. Le fixture ricreate ricevono un'identità
di database propria. Entrambe le versioni ricevono le stesse copie per misura.

~~~sh
set -eu
workspace=$PWD
evidence=/percorso/alla/directory/evidence
replica=$(mktemp -d "$TMPDIR/glifi-keyless-insert-pair.XXXXXXXX")
mkdir "$replica/prior-src" "$replica/candidate-lib" "$replica/fixtures"
git archive --format=tar --output="$replica/prior-src.tar" 63c8411
tar -xf "$replica/prior-src.tar" -C "$replica/prior-src"
rm "$replica/prior-src.tar"
cp build/libglifistore_engine.a build/libglifistore_storage.a \
   build/libglifistore_grammar.a build/libglifistore_foundation.a \
   "$replica/candidate-lib"
cp "$evidence/probe.cpp" "$evidence/run_pair.py" "$replica/"
export CLANG_FORMAT="$workspace/.tools/venv/bin/clang-format"
cd "$replica/prior-src"
scripts/dev.sh format-check
cmake -P scripts/check-documentation.cmake
cmake -S . -B "$replica/prior-build" -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DBUILD_TESTING=OFF -DGLIFISTORE_BENCHMARKS=OFF -DCMAKE_EXPORT_COMPILE_COMMANDS=ON
cmake --build "$replica/prior-build" --target glifistore_engine --parallel 2
cd "$replica"
/usr/bin/c++ -std=c++23 -O3 -DNDEBUG -arch arm64 -Iprior-src/include \
  -Wall -Wextra -Wpedantic -Werror -Wconversion -Wshadow -Wold-style-cast \
  -Wimplicit-fallthrough -Werror=unused-result -c probe.cpp -o probe.o
for variant in prior candidate
do
  if test "$variant" = prior
  then lib=prior-build
  else lib=candidate-lib
  fi
  /usr/bin/c++ -arch arm64 probe.o "$lib/libglifistore_engine.a" \
    "$lib/libglifistore_storage.a" "$lib/libglifistore_grammar.a" \
    "$lib/libglifistore_foundation.a" -framework CoreFoundation -pthread \
    -o "$variant-probe"
done
for rows in 10000 100000
do
  ./prior-probe seed "fixtures/$rows.gsdb" "$rows"
  ./prior-probe verify "fixtures/$rows.gsdb" "$rows"
done
python3 run_pair.py measure
python3 run_pair.py verify
~~~

Le misure sono nelle [osservazioni archiviate](https://github.com/gipidevdor/GlifiStore/blob/8ba430eb2cc390a59dcc2bc2d8d46da7bcf9beae/engineering/evidence/native-v3-paged-appends-local-2026-12-12/keyless-append/exact-verified.jsonl). Il file build-env.txt registra
gli strumenti, le opzioni e le verifiche di compilazione.
