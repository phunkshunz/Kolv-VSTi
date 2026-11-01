import re, shutil, sys
P = [  # repo, srcdir, Processor, Editor, demoflag, instrument?
 ("kolv","src","KolvProcessor","KolvEditor","KolvProcessor::isDemo",True),
 ("fras","src","FrasProcessor","FrasEditor","FrasProcessor::isDemo",False),
 ("smidet","src","SmidetProcessor","SmidetEditor","SmidetProcessor::isDemo",True),
 ("kulvert","Source","KulvertProcessor","KulvertEditor","KulvertProcessor::isDemo",False),
 ("smuts","src","SmutsProcessor","SmutsEditor","SmutsProcessor::isDemo",True),
 ("ventil","src","VentilProcessor","VentilEditor","VentilProcessor::isDemo",False),
 ("turbin","src","TurbinProcessor","TurbinEditor","TurbinProcessor::isDemo",True),
 ("armering","src","ArmeringProcessor","ArmeringEditor","ArmeringProcessor::isDemo",True),
 ("fukt","src","FuktProcessor","FuktEditor","fk::lite::kOn",False),
 ("span","src","SpanProcessor","SpanEditor","SpanProcessor::isDemo",True),
 ("grund","Source","GrundProcessor","GrundEditor","GrundProcessor::isDemo",True),
 ("fasfel","Source","FasfelProcessor","FasfelEditor","FasfelProcessor::isDemo",True),
 ("allanrop","src","AllanropProcessor","AllanropEditor","AllanropProcessor::isDemo",True),
]
only = sys.argv[1:]
for repo, src, Proc, Ed, demo, instr in P:
    if only and repo not in only: continue
    d = f"/home/claude/{repo}-vsti/{src}"
    shutil.copy("/home/claude/licens/Licens.h", f"{d}/Licens.h")
    # ---- processor
    p = f"{d}/PluginProcessor.cpp"; s = open(p).read()
    if "Licens.h" not in s:
        s = s.replace('#include "PluginProcessor.h"\n', '#include "PluginProcessor.h"\n#include "Licens.h"\n', 1)
        assert "Licens.h" in s, repo
        # constructor: first '{' after "Proc::Proc()" init list
        a = s.index(f"{Proc}::{Proc}()")
        b = s.index("\n{\n", a) + 3
        s = s[:b] + f"    if (! {demo}) licens::kontrollera(); // fullversionen: finns en giltig nyckel?\n" + s[b:]
        m = re.search(rf"void {Proc}::processBlock \(juce::AudioBuffer<float>& (\w+), juce::MidiBuffer&(?: (\w+))?\)\r?\n\{{\r?\n", s)
        assert m, repo
        buf, midi = m.group(1), m.group(2)
        if instr:
            body = f"{buf}.clear();" + (f" {midi}.clear();" if midi else "")
        else:
            body = f"for (int c = getTotalNumInputChannels(); c < {buf}.getNumChannels(); ++c) {buf}.clear (c, 0, {buf}.getNumSamples());" + (f" {midi}.clear();" if midi else "")
        gate = (f"    // Ingen giltig nyckel: {'tyst' if instr else 'rakt igenom'} tills maskinen låses upp\n"
                f"    if (! {demo} && ! licens::upplast().load (std::memory_order_relaxed)) {{ {body} return; }}\n")
        s = s[:m.end()] + gate + s[m.end():]
        open(p, "w").write(s)
    # ---- editor header
    h = f"{d}/PluginEditor.h"; s = open(h).read()
    if "Licens.h" not in s:
        idx = [m.end() for m in re.finditer(r'#include [^\n]+\n', s)]
        s = s[:idx[-1]] + '#include "Licens.h"\n' + s[idx[-1]:]
        a = s.index(f"class {Ed} ")
        mk = f"JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR ({Ed})"
        if s.find(mk, a) >= 0:
            b = s.index(mk, a)
            s = s[:b] + "licens::Ruta licensRuta; // fullversionen: ber om nyckeln tills maskinen är upplåst\n    " + s[b:]
        else:
            b = s.index("\n};", a)
            s = s[:b] + "\n    licens::Ruta licensRuta; // fullversionen: ber om nyckeln tills maskinen är upplåst" + s[b:]
        open(h, "w").write(s)
    # ---- editor cpp
    c = f"{d}/PluginEditor.cpp"; s = open(c).read()
    if "licensRuta" not in s:
        assert s.count("    addAndMakeVisible (sprakKnapp);") == 1, repo
        s = s.replace("    addAndMakeVisible (sprakKnapp);", f"    addAndMakeVisible (sprakKnapp);\n    if (! {demo}) addChildComponent (licensRuta);", 1)
        assert s.count("    sprakKnapp.toFront (false);") == 1, repo
        s = s.replace("    sprakKnapp.toFront (false);", "    sprakKnapp.toFront (false);\n    licensRuta.texter();\n    licensRuta.toFront (false);", 1)
        a = s.index(f"void {Ed}::resized()")
        b = s.index("\n}\n", a)
        s = s[:b] + "\n    licensRuta.setBounds (getLocalBounds());\n    licensRuta.toFront (false);" + s[b:]
        open(c, "w").write(s)
    print("ok", repo, "instrument" if instr else "effekt")
