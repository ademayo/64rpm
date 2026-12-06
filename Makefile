# SPDX-License-Identifier: MIT
IMAGE := rpm64-builder
CXX_FILES := app/src/*.cpp app/src/*.h runtime/src/*.c runtime/src/*.h examples/test-release/extras/*.c

.PHONY: all image runtime app app-sanitize clean lint format

all: runtime

image:
	docker build -t $(IMAGE) docker

app:
	mkdir -p app/build
	cd app/build && qmake6 ../64rpm.pro && $(MAKE)

app-sanitize:
	mkdir -p app/build-sanitize
	cd app/build-sanitize && qmake6 ../64rpm.pro CONFIG+=sanitize && $(MAKE)

lint:
	./scripts/lint.sh

format:
	clang-format -i $(CXX_FILES)

runtime: image
	docker run --rm --user "$(shell id -u):$(shell id -g)" -v "$(CURDIR)":/work -w /work/runtime $(IMAGE) make

clean:
	docker run --rm --user "$(shell id -u):$(shell id -g)" -v "$(CURDIR)":/work -w /work/runtime $(IMAGE) make clean
