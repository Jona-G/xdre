# My personal script, probably not too handy for you. You should:
# $ ./bootstrap
# $ ./configure
# $ make -j4
# Replace the 4 with your thread count - Matt

    #sudo pacman -S git sdl2 wxgtk3
    #git clone https://notabug.org/38_ViTa_38/xdre.git
    #cd xdre
#./bootstrap
#./configure
make -j32 #&& sudo make install
cd src && ./xdre -iwad ~/Games/Doom/Wads/Iwads/doom.wad
