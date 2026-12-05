# SPDX-License-Identifier: Apache-2.0
# WP-31 part 1: measured test of video to animation (see README.md in this folder).
import json, os, subprocess, tempfile, time, urllib.request, base64, sys
APP = os.environ.get("PINGLYMOTION_APP", "/tmp/build/src/PinglyMotion")
CWD = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "bin"))
class PM:
    def __init__(self, folder):
        work=tempfile.mkdtemp(prefix="pm-"); self.cf=os.path.join(work,"control.json")
        home=os.path.join(work,"home"); cfg=os.path.join(home,".config","PinglyMotion"); os.makedirs(cfg)
        for n in ("PinglyMotion-Development.ini","PinglyMotion.ini"):
            open(os.path.join(cfg,n),"w").write("[user_settings]\n1.0\\welcome_seen=true\n1.0\\expert_mode=true\n1.0\\tips_on=false\n")
        env=dict(os.environ,PINGLYMOTION_CONTROL_FILE=self.cf,PINGLYMOTION_CONTROL_FOLDER=folder,HOME=home,XDG_CONFIG_HOME=os.path.join(home,".config"))
        self.p=subprocess.Popen([APP,"--control"],env=env,cwd=CWD,stdin=subprocess.DEVNULL,stdout=open(work+"/log","wb"),stderr=subprocess.STDOUT)
        for _ in range(180):
            try:
                i=json.load(open(self.cf))
                if i.get("pid")==self.p.pid and i.get("token"): self.i=i; break
            except Exception: pass
            time.sleep(0.5)
        time.sleep(2); self.log=work+"/log"
    def cmd(self, **body):
        r=urllib.request.Request(self.i["url"]+"/api",data=json.dumps(body).encode(),headers={"Authorization":"Bearer "+self.i["token"],"Content-Type":"application/json"})
        try:
            with urllib.request.urlopen(r,timeout=60) as resp: return json.load(resp)
        except urllib.error.HTTPError as e: return json.load(e)
    def close(self): self.p.kill()
