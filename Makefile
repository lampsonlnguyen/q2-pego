.PHONY: all check platform clean audit solve bench host-validation
UPSTREAM := 7c1107880171d9d08d1e9891305a4192a1552a1b
all: platform
	sh build.sh
platform:
	mkdir -p build
	test -d build/upstream/.git || git clone https://github.com/lampsonlnguyen/q2-zuma.git build/upstream
	git -C build/upstream checkout --detach $(UPSTREAM)
	python3 tools/platform.py build/upstream build/platform
check: platform
	python3 tools/langpack.py check
	cc -std=gnu11 -O1 -g -Wall -Wextra -Werror -fsanitize=address,undefined -Isrc tests/lang_check.c src/q2_lang.c -o build/lang-check
	build/lang-check lang
	cc -std=c11 -O2 -Wall -Wextra -Werror -Isrc -Ibuild/platform tests/engine_test.c src/engine.c src/level_runtime.c src/level_data.c src/geometry.c src/audio.c src/music.c src/progress.c src/catalog.c src/challenge.c src/duel.c build/platform/gfx.c build/platform/zip.c -lm -o build/engine-test
	build/engine-test $(if $(IPG),"$(IPG)")
	cc -std=c11 -O2 -Wall -Wextra -Werror -Isrc -Ibuild/platform tests/format_test.c src/level_data.c src/catalog.c build/platform/zip.c -o build/format-test
	build/format-test $(if $(IPG),"$(IPG)")
	cc -std=c11 -O2 -Wall -Wextra -Werror -Isrc -Ibuild/platform tests/smoke.c src/*.c build/platform/gfx.c build/platform/zip.c -lm -o build/smoke-test
	python3 tests/smoke.py $(if $(IPG),"$(IPG)")
	cc -std=c11 -O2 -Wall -Wextra -Werror -Isrc -Ibuild/platform tests/solve.c src/engine.c src/level_runtime.c src/level_data.c src/geometry.c src/catalog.c build/platform/gfx.c build/platform/zip.c -lm -o build/solve-test
	build/solve-test
audit: platform
	test -n "$(IPG)"
	cc -std=c11 -O2 -Wall -Wextra -Werror -Isrc -Ibuild/platform tests/level_audit.c src/engine.c src/level_runtime.c src/level_data.c src/geometry.c src/catalog.c build/platform/gfx.c build/platform/zip.c -lm -o build/level-audit
	build/level-audit "$(IPG)"
solve: platform
	test -n "$(IPG)"
	cc -std=c11 -O2 -Wall -Wextra -Werror -Isrc -Ibuild/platform tests/solve.c src/engine.c src/level_runtime.c src/level_data.c src/geometry.c src/catalog.c build/platform/gfx.c build/platform/zip.c -lm -o build/solve-test
	build/solve-test "$(IPG)" $(if $(TRIES),$(TRIES),2)
bench: platform
	cc -std=c11 -O2 -Wall -Wextra -Werror -Isrc -Ibuild/platform tests/bench.c src/engine.c src/level_runtime.c src/level_data.c src/geometry.c src/catalog.c src/duel.c build/platform/gfx.c build/platform/zip.c -lm -o build/bench-test
	build/bench-test $(if $(IPG),"$(IPG)")
	cc -std=c11 -O2 -Wall -Wextra -Werror -Wno-unused-function -Isrc -Ibuild/platform tests/draw_bench.c $(filter-out src/game.c,$(wildcard src/*.c)) build/platform/gfx.c build/platform/zip.c -lm -o build/draw-bench
	NOHASH=1 build/draw-bench 2000
host-validation: platform
	cc -std=c11 -O2 -Wall -Wextra -Werror -Isrc -Ibuild/platform tests/validate.c src/engine.c src/level_runtime.c src/level_data.c src/geometry.c src/catalog.c src/challenge.c src/duel.c build/platform/gfx.c build/platform/zip.c -lm -o build/validate-test
	build/validate-test
	cc -std=c11 -O2 -Wall -Wextra -Werror -Isrc -Ibuild/platform tests/level_audit.c src/engine.c src/level_runtime.c src/level_data.c src/geometry.c src/catalog.c build/platform/gfx.c build/platform/zip.c -lm -o build/level-audit
clean:
	rm -rf build dist
