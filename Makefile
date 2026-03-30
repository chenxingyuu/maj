# Makefile for mahjong core / Python bindings

# 告诉 Make 这些目标不是实际文件名
.PHONY: help build test clean install

# 帮助文档，执行 make 不带参数
.DEFAULT: help

PYBIND11_DIR := $(shell uv run python -c "import pybind11, sys; sys.stdout.write(pybind11.get_cmake_dir())")

# 显示帮助信息
help:
	@echo "Usage: make [target]"
	@echo ""
	@echo "Targets:"
	@echo "  build           构建 C++ 核心库与 Python 模块"
	@echo "  test            运行 C++ 测试"
	@echo "  clean           清理构建文件"
	@echo "  install         安装 Python 模块"
	@echo "  help            显示帮助信息"

build:
	cmake -S . -B build -DBUILD_PYTHON=ON -DBUILD_TESTS=ON -Dpybind11_DIR=$(PYBIND11_DIR)
	cmake --build build -j4
	cp build/src/mahjong_cpp*.so .

test:
	cmake --build build --target test -v 

clean:
	rm -rf build

install:
	uv pip install .