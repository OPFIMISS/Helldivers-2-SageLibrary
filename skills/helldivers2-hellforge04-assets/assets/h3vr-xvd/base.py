import UnityPy, numpy as np,os
from UnityPy.helpers.MeshHelper import MeshHandler
from scipy.spatial.transform import Rotation
from pathlib import Path
os.chdir(Path(__file__).parent);e=UnityPy.load('late_xvd_bo7wi')
def vec(v):return np.array([v.x,v.y,v.z])
def mat(t):
 q=t.m_LocalRotation;a=np.eye(4);a[:3,:3]=Rotation.from_quat([q.x,q.y,q.z,q.w]).as_matrix()@np.diag(vec(t.m_LocalScale));a[:3,3]=vec(t.m_LocalPosition);return a
def world(t):return world(t.m_Father.read())@mat(t) if t.m_Father.path_id else mat(t)
def name(t):return t.m_GameObject.read().m_Name
def path(t):return (path(t.m_Father.read())+'/' if t.m_Father.path_id else '')+name(t)
