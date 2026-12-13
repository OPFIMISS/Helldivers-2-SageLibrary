from base import *
import json
from PIL import Image
out=Path('art/cod-iw/xvd');out.mkdir(parents=True,exist_ok=True)
parts=[];tex={x.peek_name():x for x in e.objects if x.type.name=='Texture2D'}
for ob in e.objects:
 if ob.type.name!='Transform':continue
 t=ob.read();g=t.m_GameObject.read();w=world(t);pn=path(t)
 if not (pn.startswith('XVD 1075 Energy AMR/') or pn.startswith('XVD Magazine 1/Viz/Mag/SM_AT_SR02_MAG_DFL')):continue
 for c in g.m_Component:
  if c.component.type.name!='MeshFilter':continue
  m=c.component.read().m_Mesh
  if not m.path_id or m.file_id:continue
  m=m.read();nm=m.m_Name
  if nm=='Glass':continue
  h=MeshHandler(m);h.process();A=np.array([[0,0,1],[-1,0,0],[0,1,0]])@w[:3,:3]
  v=np.array(h.m_Vertices)@A.T+np.array([w[2,3],-w[0,3],w[1,3]]);n=np.array(h.m_Normals)@np.linalg.inv(A);n/=np.maximum(1e-9,np.linalg.norm(n,axis=1)[:,None]);uv=np.array(h.m_UV0)[:,:2];uv[:,1]=1-uv[:,1]
  tri=np.concatenate(h.get_triangles());a,b,d=v[tri].transpose(1,0,2)
  if np.mean(np.sum(np.cross(b-a,d-a)*n[tri[:,0]],axis=1)>0)>.5:tri=tri[:,::-1]
  key='MI_'+nm.split('.')[0][3:];key=key.replace('MI_WPN','MI_WPN');short=key.split('_')[-1];short='core' if key=='MI_WPN_SR02' else short
  print(nm,key,len(v),len(tri),flush=True)
  files={k:short+'_'+k+'.png' for k in ['albedo','normal','mra']}
  if not (out/files['mra']).exists():
   for typ,tag in [('albedo',' BaseColor'),('normal',' normal'),('mra',' alloy')]:
    name=key+tag
    if name not in tex and typ=='albedo':name='T_AT_SR02_SCO_ADJ_LR_01_B'
    im=tex[name].read().image
    if typ=='normal':im=Image.merge('RGB',(im.getchannel('A'),im.getchannel('G').point(lambda v:255-v),Image.new('L',im.size,255)))
    if typ=='mra':im=Image.merge('RGB',(im.getchannel('R'),im.getchannel('A').point(lambda v:255-v),im.getchannel('B'))).resize((512,512),Image.Resampling.LANCZOS)
    im.save(out/files[typ],compress_level=1)
  parts.append(dict(material='xvd_'+short,textures=files,positions=v.round(7).tolist(),normals=n.round(6).tolist(),uvs=uv.round(7).tolist(),indices=tri.flatten().tolist(),bones=['j_mag' if 'MAG_DFL' in nm else 'body']*len(v)))
(out/'model.json').write_text(json.dumps(dict(sourceMuzzle=[.6366,0,-2.5513],parts=parts),separators=(',',':')))
