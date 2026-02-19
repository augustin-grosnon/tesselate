#!/bin/bash

echo "[1/3] Building C++ drivers..."
make clean
make
if [ $? -ne 0 ]; then
    echo "ERROR: Build failed!"
    exit 1
fi
echo "C++ drivers built successfully"
echo ""

echo "[2/3] Installing npm dependencies..."
cd .vscode/extensions/src-lsp
npm install
if [ $? -ne 0 ]; then
    echo "ERROR: npm install failed!"
    exit 1
fi
echo "npm dependencies installed"
echo ""

echo "[3/3] Compiling TypeScript extension..."
npm run compile
if [ $? -ne 0 ]; then
    echo "ERROR: TypeScript compilation failed!"
    exit 1
fi
echo "TypeScript compiled successfully"
echo ""

cd ../../..
