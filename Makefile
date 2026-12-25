# Hare - top level Makefile
#
.PHONY: all
all:
	$(MAKE) -f Makefile_libHare OBJ_DIR="objects_libhare" $*
	$(MAKE) -f Makefile_Encoders OBJ_DIR="objects_encoder" $*
	$(MAKE) -f Makefile_Hare OBJ_DIR="objects_hare" $*
	mkdir -p dist/add-ons
	cp -af objects_hare/Hare dist
	cp -af src/Encoders/FFMPEGEncoder/objects_encoder/FFMPEG-FLAC dist/add-ons
	cp -af src/Encoders/MP3GoGo/objects_encoder/MP3-GoGo dist/add-ons
	cp -af src/Encoders/MP3Lame/objects_encoder/MP3-Lame dist/add-ons
	cp -af src/Encoders/OGGEncoder/objects_encoder/OGG-Encoder dist/add-ons
	@echo "The Build has Finished!"

%:
	$(MAKE) -f Makefile_libHare OBJ_DIR="objects_libhare" $@
	$(MAKE) -f Makefile_Encoders OBJ_DIR="objects_encoder" $@
	$(MAKE) -f Makefile_Hare OBJ_DIR="objects_hare" $@
	rm -rf dist
	@echo "Hare has been cleaned"
Makefile:
