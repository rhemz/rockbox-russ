# voicestrings.pl VIDFILE CORRECTIONS [ENGINE] VENDOR > strings.tsv
# Reads genlang -o output (id:/voice: pairs), applies Rockbox's
# voice-corrections.txt rules for english + ENGINE (default sapi) + VENDOR
# (same logic as tools/voice.pl loadvoicecorrect/correct_string), prints
# "ID\tTEXT" lines for every non-empty, non-NOT_USED voice string.
use strict; use warnings;
my ($vid, $corrfile, $engine_name, $vendor) =
    @ARGV == 3 ? (@ARGV[0, 1], 'sapi', $ARGV[2]) : @ARGV;
my @corr;
open(my $c, '<', $corrfile) or die "corrections: $!";
while (my $line = <$c>) {
    my $sep = substr($line, 0, 1);
    next if $sep =~ m/\s+/;
    chomp($line);
    $line =~ s/^.//;
    my ($lang, $engine, $vend, $search, $replace, $mod) = split(/\Q$sep\E/, $line);
    next unless 'english' =~ m/$lang/;
    next unless $engine_name =~ m/$engine/;
    next unless $vendor =~ m/$vend/;
    push @corr, "s$sep$search$sep$replace$sep" . ($mod // '');
}
close($c);
open(my $v, '<', $vid) or die "vid: $!";
my $id = '';
binmode(STDOUT, ':raw');
while (my $line = <$v>) {
    $line =~ s/\r?\n$//;
    if ($line =~ /^id: (.*)$/) { $id = $1; }
    elsif ($line =~ /^voice: "(.*)"$/) {
        my $s = $1;
        if ($id !~ /^NOT_USED_/ && $s ne '') {
            foreach my $r (@corr) { eval('$s =~ ' . $r . ';'); }
            print "$id\t$s\n";
        }
        $id = '';
    }
}
