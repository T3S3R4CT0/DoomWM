clang -O3 -march=native -Wall -Werror -Wextra \
    src/main.c -o DoomWM  \
    $(pkg-config --cflags --libs xcb) $(pkg-config --cflags --libs xcb-keysyms) $(pkg-config --cflags --libs xcb-ewmh) 
