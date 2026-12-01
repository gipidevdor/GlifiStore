;;; .gdev-project.eld --- Profili operativi di GlifiStore -*- lisp-data -*-
;; CMakePresets.json e scripts/dev.sh definiscono strumenti, opzioni e verifiche.
;; I preset pubblici condividono build/. Dopo un cambio di profilo, configura
;; l'albero prima di compilarlo. Le verifiche di dev.sh lo configurano da sé.
(:version 1
 :profiles
 (("Debug"
   :configure ("cmake" "--preset" "debug")
   :build ("cmake" "--build" "--preset" "debug")
   :test ("ctest" "--preset" "debug")
   :clean ("cmake" "--build" "--preset" "debug" "--target" "clean")
   :run ("./build/glifistore")
   :debug (:adapter lldb :program "build/glifistore"))
  ("Verifica rapida"
   :configure ("cmake" "--preset" "debug")
   :build ("cmake" "--build" "--preset" "quick")
   :test ("./scripts/dev.sh" "check"))
  ("ASan/UBSan"
   :configure ("cmake" "--preset" "sanitizers")
   :build ("cmake" "--build" "--preset" "sanitizers")
   :test ("./scripts/dev.sh" "verify"))
  ("TSan"
   :configure ("cmake" "--preset" "tsan")
   :build ("cmake" "--build" "--preset" "tsan")
   :test ("./scripts/dev.sh" "races"))
  ("Analisi statica"
   :configure ("cmake" "--preset" "analyze")
   :build ("cmake" "--build" "--preset" "analyze")
   :test ("./scripts/dev.sh" "analyze"))
  ("Copertura"
   :configure ("cmake" "--preset" "coverage")
   :build ("cmake" "--build" "--preset" "coverage")
   :test ("./scripts/dev.sh" "coverage"))
  ("Fuzzing"
   :configure ("cmake" "--preset" "fuzz")
   :build ("cmake" "--build" "--preset" "fuzz")
   :test ("./scripts/dev.sh" "fuzz"))
  ("Release"
   :configure ("cmake" "--preset" "release")
   :build ("cmake" "--build" "--preset" "release")
   :test ("ctest" "--preset" "release"))))
