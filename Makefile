all:
%:
	$(MAKE) -C build $@

docker/%:
	docker run --rm -t --user `id -u`:`id -g` -v `pwd`:`pwd` -w `pwd` `docker build -q - < tools/docker/Dockerfile` $(MAKE) $*
