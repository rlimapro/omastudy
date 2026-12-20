import subprocess,time,os,signal,sys
for cmd,w in ((['./cl.sh','-','sonnet'],5),(['./cx.sh','-','gpt-6-luna',os.getcwd()+'/x3.out'],14)):
    f=open('longo.txt'); o=open(cmd[0][2:4]+'3.jsonl','w')
    p=subprocess.Popen(cmd,stdin=f,stdout=o,stderr=subprocess.STDOUT,start_new_session=True)
    time.sleep(w); print('vivo',p.poll()); t=time.time(); os.killpg(p.pid,signal.SIGTERM)
    try: print(cmd[0],'rc',p.wait(8),round(time.time()-t,2))
    except Exception as e: print('SIGKILL'); os.killpg(p.pid,9); p.wait()
    print('restantes',subprocess.run(['pgrep','-g',str(p.pid)],capture_output=True,text=True).stdout)
