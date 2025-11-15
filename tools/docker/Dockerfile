FROM ubuntu:24.04

ARG gcc_urls='https://developer.arm.com/-/media/Files/downloads/gnu/13.3.rel1/binrel/arm-gnu-toolchain-13.3.rel1-x86_64-arm-none-eabi.tar.xz'
ARG sha256sum=95c011cee430e64dd6087c75c800f04b9c49832cc1000127a92a97f9c8d83af4

RUN apt-get update && apt-get install -y \
                clang-tidy \
                gcc \
                git \
                make \
                wget \
                xz-utils \
	&& for url in $gcc_urls; do \
		wget -O gcc-arm-none-eabi.tar.xz $url \
		&& echo "${sha256sum} *gcc-arm-none-eabi.tar.xz" | sha256sum -c - \
		&& break; \
	   done \
	&& tar Jxf gcc-arm-none-eabi.tar.xz -C /usr/local --strip-components=1 \
	&& rm gcc-arm-none-eabi.tar.xz \
	&& apt-get clean && rm -rf /var/lib/apt/lists/*
