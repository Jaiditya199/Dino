#!/bin/bash

# Compile the game
g++ -std=c++17 -I/opt/homebrew/include -I/opt/homebrew/include/SDL2 \
    -L/opt/homebrew/lib Dino.cpp -lSDL2 -lSDL2_ttf -o dino

# If compilation succeeded, run the game
if [ $? -eq 0 ]; then
    echo "✅ Build successful! Launching Dino..."
    ./dino
else
    echo "❌ Build failed!"
fi
