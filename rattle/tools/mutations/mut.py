import sys,subprocess,shutil,re,os
HERE=os.path.dirname(os.path.abspath(__file__))
R=os.path.normpath(os.path.join(HERE,'..','..'))+'/'; S=HERE+'/'
def mut(name, file, old, new, target='//flash_radix_tree', crate='flash_radix_tree (pending unproved)', count=1, save=None):
    p=R+file; orig=open(p).read()
    if orig.count(old)<1: print(f"MUT {name}: OLD TEXT NOT FOUND"); return
    open(p,'w').write(orig.replace(old,new,count))
    try:
        r=subprocess.run([S+'prooflog.sh',crate,'CODE MUTATION (must fail): '+name,'build',target],cwd=R,capture_output=True,text=True)
        runfile=r.stdout.splitlines()[0].strip()
        out=open(runfile).read()
        if save:
            os.makedirs(save,exist_ok=True)
            open(os.path.join(save,re.sub(r'[^A-Za-z0-9]+','_',name).strip('_')+'.txt'),'w').write('MUTATION: '+name+'\n--- replaced:\n'+old+'\n--- with:\n'+new+'\n--- build output:\n'+out)
        if 'Build completed successfully' in out: print(f"MUT {name}: PASSED (BAD)")
        else:
            goals=[l.strip()[:260] for l in out.splitlines() if l.startswith('    goal ')]
            errs=[l[:150] for l in out.splitlines() if l.startswith('error')]
            print(f"MUT {name}: refused, {len(errs)} error(s)")
            for e in errs: print("   E:",e)
            for g in goals: print("   G:",g)
    finally:
        open(p,'w').write(orig)
