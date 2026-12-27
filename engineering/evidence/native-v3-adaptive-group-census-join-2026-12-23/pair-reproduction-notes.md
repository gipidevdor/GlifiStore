# Cold compound-index measurement reproduction

The unchanged prior probe and runner retain the exact reopened and retained-checkpoint boundaries across 1k, 10k, 100k and one million rows. Use the detached prior and candidate source trees and their native Release archives, and preserve the exact production source manifests.

```sh
iteration=/private/var/tmp/glifistore-next.wne1hy2y
evidence=engineering/evidence/native-v3-adaptive-group-census-join-2026-12-23
cp "$evidence/pair_probe.cpp" "$evidence/pair_campaign.py" "$evidence/pair-build-probes.py" "$iteration/"
python3 -B "$iteration/pair-build-probes.py" "$iteration" prior "$evidence/prior-source-sha256.txt"
python3 -B "$iteration/pair-build-probes.py" "$iteration" candidate "$evidence/candidate-source-sha256.txt"
python3 -B "$iteration/pair_campaign.py" run --prior "$iteration/pair-prior" --candidate "$iteration/pair-candidate" --scratch "$iteration" --output "$iteration/pair-results" --boundary reopen --repeats 3
python3 -B "$iteration/pair_campaign.py" verify "$iteration/pair-results" --boundary reopen
python3 -B "$iteration/pair_campaign.py" run --prior "$iteration/pair-prior" --candidate "$iteration/pair-candidate" --scratch "$iteration" --output "$iteration/pair-retained-checkpoint-results" --boundary retained-checkpoint --repeats 3
python3 -B "$iteration/pair_campaign.py" verify "$iteration/pair-retained-checkpoint-results" --boundary retained-checkpoint
```

The build script verifies every source manifest member before and after the link and verifies archive stability. The campaign independently checks both executable and archive inventories, probe and runner hashes, and the complete row and payload oracle reported by every accepted arm. The offline verifier reproduces all summary rows and rendered reports and checks both adjacent source manifest digests, including when its binaries have been removed. Keep build, test and unrelated timing activity idle during each measured profile. The retained-checkpoint warmup is an exact missing-pair DELETE and rollback on a reopened owner; its interval covers full checkpoint admission. The later UPDATE and DELETE preparation and durable commit/checkpoint intervals remain separate.
