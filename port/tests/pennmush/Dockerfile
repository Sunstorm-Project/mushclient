FROM debian@sha256:f9c6a2fd2ddbc23e336b6257a5245e31f996953ef06cd13a59fa0a1df2d5c252
RUN apt-get update && apt-get install -y --no-install-recommends build-essential perl libssl-dev zlib1g-dev ca-certificates && rm -rf /var/lib/apt/lists/*
COPY pennmush-95ad3511d0410b9e132f140fabc4ca7afec433da /opt/pennmush
WORKDIR /opt/pennmush
RUN ./configure --disable-sql --disable-nls --disable-info_slave --disable-ssl_slave && make -j4 && make update && make install
RUN perl -pi -e 's/^mud_name .*/mud_name Sunstorm MUSHclient Test/; s/^use_dns .*/use_dns no/; s/^pueblo .*/pueblo yes/; s/^ip_addr\s*$/ip_addr 0.0.0.0/' game/mush.cnf && useradd -u 1000 -m mush && chown -R mush:mush /opt/pennmush
USER mush
WORKDIR /opt/pennmush/game
EXPOSE 4201
ENV LANG=C.UTF-8
CMD ["./restart","--no-session"]
