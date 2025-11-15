#!/usr/bin/env perl

use strict;
use warnings;

use Cwd qw(cwd);

my @wd = (cwd);
my $sep = "";
my %cache;
my %include_cache;

print("[\n");
while (<>) {
	if (/make\[\d+\]: Entering directory [`"'](.*)[`"']/) {
		push @wd, $1;
	}
	if (/make\[\d+\]: Leaving directory .*'/) {
		pop @wd;
	}
	if (/^(\S*-?(?:g?cc|[gc]++|clang(?:\+\+)?)(?:-\S*)?) /) {
		my $arg0 = $1;
		my $compiler;
		my @includes;
		my ($file) = ($_ =~ /(\S+\.(?:c|cpp|cc|cxx|s))\W+/) or next;
		my $lang = $file =~ /\S+\.(?:cpp|cc|cxx)/ ? "c++" : "c";
		if (not exists $cache{$arg0}) {
			$compiler = `which $arg0` or next;
			chomp $compiler;
			$cache{$arg0} = $compiler;
		} else {
			$compiler = $cache{$arg0};
		}
		if (not exists $include_cache{$arg0 . $lang}) {
			@includes = `echo | $compiler -E -Wp,-v -x $lang - 2>&1 >/dev/null | grep '^ .*'`;
			chomp @includes;
			$include_cache{$arg0 . $lang} = [@includes];
		} else {
			@includes = @{$include_cache{$arg0 . $lang}};
		}
		my $cmdline = $_ =~ s/^$arg0/$compiler/r;
		chomp $cmdline;
		foreach my $include (@includes) {
			$cmdline .= " -isystem${include}";
		}
		$cmdline =~ s/([\"])/\\$1/g;
		print(qq($sep  { "directory": "$wd[-1]",\n    "command": "$cmdline",\n    "file": "$file"\n  }));
		$sep = ",\n";
	}
}
print("\n]\n");
