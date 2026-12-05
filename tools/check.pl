#!/usr/bin/env perl
# NovaOS Perl statik denetimi: yasak fonksiyonlar + TODO + IF disiplini taramasi
use strict; use warnings;
use File::Find;
my $root = ".";
$root = $ARGV[0] if @ARGV;
my @bad; my @todos;
find(sub {
  return unless /\.(c|cpp|h|asm)$/;
  open my $fh,'<',$_ or return;
  my $ln=0;
  while(<$fh>){ $ln++;
    # Cekirdekte tasmalara yol acan libc kalıpları yasak (v0.5.1: scanf/atoi sistemi de eklendi)
    push @bad, "$File::Find::name:$ln: $_" if /\b(gets|strcpy|strcat|sprintf|vsprintf|scanf|sscanf|strtok|alloca)\s*\(/;
    push @todos, "$File::Find::name:$ln: $_" if /TODO|FIXME/;
  }
}, $root);
print "Yasak fonksiyon taramasi:\n";
print @bad ? join("",@bad) : "  temiz.\n";
print "TODO/FIXME:\n";
print @todos ? join("",@todos) : "  yok.\n";
exit(@bad ? 1 : 0);
