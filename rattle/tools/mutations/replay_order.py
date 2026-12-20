# Replays of wrong-neighbour mutations of the ordering helpers, each with the written answers ADAPTED to the mutant
# so that everything but the ordering goal is still proved. The ordering goal (`placed`, `before`, `greatest`) is
# left with no answer, and the build must list it as unproved. Code and proofs/Tree.antt are restored afterwards
# (Tree.antt is generated; `python3 tools/gen_tree_answers.py --check` confirms).
import sys,subprocess,re,os
HERE=os.path.dirname(os.path.abspath(__file__))
R=os.path.normpath(os.path.join(HERE,'..','..'))+'/'; S=HERE+'/'
L=R+'flash_radix_tree/src/lib.rt'; T=R+'flash_radix_tree/proofs/Tree.antt'
SV=R+'results/replay_order/'
def drop(t, goal):
    # take out the answer of `goal` and its name from the list of goals used
    i=t.index(f"\npub {goal} "); j=t.find("\npub ", i+1); j=len(t) if j<0 else j
    t=t[:i]+("\n" if j==len(t) else "")+t[j:]
    a=f"    {goal}-goal,\n"; b=f",\n    {goal}-goal\n"
    assert a in t or b in t, goal
    return t.replace(a,"",1) if a in t else t.replace(b,"\n",1)
def replay(name, code, drops, patches):
    lib=open(L).read(); tree=open(T).read()
    try:
        s=lib
        for o,n in code:
            assert s.count(o)==1,(name,o); s=s.replace(o,n,1)
        t=tree
        for g in drops: t=drop(t,g)
        for o,n in patches:
            assert t.count(o)>=1,(name,o[:80]); t=t.replace(o,n)
        open(L,'w').write(s); open(T,'w').write(t)
        r=subprocess.run([S+'prooflog.sh','flash_radix_tree','REPLAY (must leave the ordering goal unproved): '+name,'build','//flash_radix_tree'],cwd=R,capture_output=True,text=True)
        out=open(r.stdout.splitlines()[0].strip()).read()
        os.makedirs(SV,exist_ok=True)
        open(SV+re.sub(r'[^A-Za-z0-9]+','_',name).strip('_')+'.txt','w').write('REPLAY: '+name+'\n--- code:\n'+'\n'.join(o+'\n  ->\n'+n for o,n in code)+'\n--- answers dropped: '+', '.join(drops)+'\n--- answers adapted:\n'+'\n'.join(o+'\n  ->\n'+n for o,n in patches)+'\n--- build output:\n'+out)
        print("REPLAY",name,": ", "PASSED (BAD)" if 'Build completed successfully' in out else "refused")
        for l in out.splitlines():
            if l.startswith('error'): print("   E:",l[:170])
            if l.startswith('    goal '): print("   G:",l.strip()[:230])
    finally:
        open(L,'w').write(lib); open(T,'w').write(tree)
FRONT='''(omega, known.null_mut.ensures.value, out, found_real (heap known.args.nodes.old) root key shape known.args.node.address e found, found_node known.args.nodes.old known.args.node (e, found, is))'''
X=[
("link_word links at the front of the list, whatever the key",
 [("    words::link_after(nodes, first_word, node, prev);", "    let _ = prev;\n    words::link_after(nodes, first_word, node, ptr::null_mut());")],
 ['link_word-returns-clause-placed'],
 [('''    let (i, link) =
        can_link known.args.nodes.old order known.args.node known.prev_word_node-prev.result known.requires.shaped can
          known.prev_word_node-prev.ensures.word in
    (order, i, list, link)''', f'''    let (_, out, (e, found, is, _)) = can in
    let (root, key, shape) = known.requires.shaped in
    (order, 0, list, {FRONT})'''),
  ('''      let (i, link) =
          can_link known.args.nodes.old order known.args.node known.prev_word_node-prev.result known.requires.shaped can
            known.prev_word_node-prev.ensures.word in
      ( with_one order i known.args.node
      , known.link_after.ensures.linked order i list link''', f'''      let (_, out, (e, found, is, _)) = can in
      let (root, key, shape) = known.requires.shaped in
      let i : ℕ = 0 in
      ( with_one order i known.args.node
      , known.link_after.ensures.linked order i list {FRONT}'''),
  ("(threaded_linked (heap known.args.nodes.old) order i known.args.node link.0 can)", "(threaded_linked (heap known.args.nodes.old) order i known.args.node omega can)"),
  ("from Rattle.std.specs.Collections.BTree use entries\n", "from Rattle.std.specs.Collections.BTree use entries\nfrom Rattle.flash_radix_tree.crate.proofs.Heap use found_node\n"),
 ]),
]
X+=[
("link_word links at the front: the `placed` answer adapted too, to show what it lacks",
 X[0][1],
 [],
 X[0][3]+[("""        known.args.node known.prev_word_node-prev.result es word v awaits known.prev_word_node-prev.ensures.word
        known.prev_word_node-prev.ensures.before known.link_after.ensures.kept known.link_after.ensures.linked""", """        known.args.node known.null_mut.result es word v awaits (λ root' key' shape'. inl known.null_mut.ensures.value)
        known.prev_word_node-prev.ensures.before known.link_after.ensures.kept known.link_after.ensures.linked""")]),
("prev_word_node stops climbing: null when the parent is not a word and has no earlier sibling",
 [("            return parent;\n        }\n        current = parent;\n    }", "            return parent;\n        }\n        return ptr::null_mut();\n    }")],
 ['prev_word_node-loop-parent-preserved'],
 [("known.loop-parent.current", "known.args.node")]),
("prev_sibling gives the first sibling below the byte, not the greatest",
 [("children.range(..key).next_back()", "children.range(..key).next()")],
 ['prev_sibling-returns-clause-greatest'],
 [("next_back", "next")]),
]
only=sys.argv[1:]
for n,c,d,p in X:
    if only and not any(x in n for x in only): continue
    replay(n,c,d,p)
