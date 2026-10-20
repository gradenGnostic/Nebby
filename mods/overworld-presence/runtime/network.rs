// Small, bounded, nonblocking LAN transport. Only poses cross this boundary.
use std::{io,net::{SocketAddr,UdpSocket},time::{Duration,Instant,SystemTime,UNIX_EPOCH}};
const JOINTS:usize=96;
const SIZE:usize=72+JOINTS*40;
const CHUNK:usize=1024;
const PARTS:usize=SIZE.div_ceil(CHUNK);
const HEADER:usize=32;
#[derive(Clone,Copy,Debug,PartialEq)]
#[repr(C)]
pub struct Pose {
    pub active:u32,pub x:f32,pub y:f32,pub z:f32,pub yaw:f32,
    pub model:u32,pub outfit_valid:u32,pub outfit:[u8;40],pub joint_count:u32,
    pub joints:[[f32;10];JOINTS],
}
impl Default for Pose {fn default()->Self{Self{active:0,x:0.,y:0.,z:0.,yaw:0.,model:0,outfit_valid:0,outfit:[0;40],joint_count:0,joints:[[0.;10];JOINTS]}}}
impl Pose {
    fn valid(&self)->bool {
        self.active<=1&&self.outfit_valid<=1&&self.model<=4095&&self.joint_count as usize<=JOINTS&&
        [self.x,self.y,self.z].iter().all(|n|n.is_finite()&&n.abs()<=1_000_000.)&&self.yaw.is_finite()&&self.yaw.abs()<=1000.&&
        self.joints[..self.joint_count as usize].iter().all(|j|j.iter().all(|n|n.is_finite()&&n.abs()<=100_000.))
    }
}
fn room_hash(s:&str)->u64{s.bytes().fold(0xcbf29ce484222325u64,|h,b|(h^u64::from(b)).wrapping_mul(0x100000001b3))}
fn encode(p:&Pose)->[u8;SIZE]{
    let mut b=[0;SIZE];b[..4].copy_from_slice(&p.active.to_le_bytes());
    for(i,n)in[p.x,p.y,p.z,p.yaw].iter().enumerate(){b[4+i*4..8+i*4].copy_from_slice(&n.to_le_bytes());}
    b[20..24].copy_from_slice(&p.model.to_le_bytes());b[24..28].copy_from_slice(&p.outfit_valid.to_le_bytes());b[28..68].copy_from_slice(&p.outfit);b[68..72].copy_from_slice(&p.joint_count.to_le_bytes());
    for(i,n)in p.joints.iter().flatten().enumerate(){b[72+i*4..76+i*4].copy_from_slice(&n.to_le_bytes());}b
}
fn decode(b:&[u8;SIZE])->Option<Pose>{
    let u=|i|u32::from_le_bytes(b[i..i+4].try_into().unwrap());
    let mut p=Pose{active:u(0),x:f32::from_bits(u(4)),y:f32::from_bits(u(8)),z:f32::from_bits(u(12)),yaw:f32::from_bits(u(16)),model:u(20),outfit_valid:u(24),joint_count:u(68),..Pose::default()};p.outfit.copy_from_slice(&b[28..68]);
    for(i,n)in p.joints.iter_mut().flatten().enumerate(){*n=f32::from_bits(u(72+i*4));}p.valid().then_some(p)
}
fn packet(room:u64,session:u64,seq:u32,part:usize,data:&[u8;SIZE])->Vec<u8>{
    let start=part*CHUNK;let end=(start+CHUNK).min(SIZE);let mut b=vec![0;HEADER+end-start];b[..4].copy_from_slice(b"NBMP");b[4]=2;b[5]=part as u8;b[6]=PARTS as u8;
    b[8..16].copy_from_slice(&room.to_le_bytes());b[16..24].copy_from_slice(&session.to_le_bytes());b[24..28].copy_from_slice(&seq.to_le_bytes());b[HEADER..].copy_from_slice(&data[start..end]);b
}
struct Pending {from:SocketAddr,session:u64,seq:u32,mask:u32,data:[u8;SIZE]}
pub struct Peer {
    socket:UdpSocket,target:Option<SocketAddr>,join_target:Option<SocketAddr>,room:u64,session:u64,seq:u32,
    received:Option<(u64,u32,Pose,Instant)>,last_send:Option<Instant>,pending:Option<Pending>,
}
impl Peer {
    pub fn new(bind:SocketAddr,target:Option<SocketAddr>,room:&str)->io::Result<Self>{
        let socket=UdpSocket::bind(bind)?;socket.set_nonblocking(true)?;
        let session=SystemTime::now().duration_since(UNIX_EPOCH).unwrap_or_default().as_nanos()as u64^u64::from(std::process::id());
        Ok(Self{socket,target,join_target:target,room:room_hash(room),session,seq:0,received:None,last_send:None,pending:None})
    }
    pub fn from_env()->Result<Option<Self>,String>{
        if std::env::var("NEBBY_PRESENCE_ENABLED").as_deref()!=Ok("1"){return Ok(None);}
        let role=std::env::var("NEBBY_PRESENCE_ROLE").unwrap_or_else(|_|"host".into());
        if role!="host"&&role!="join"{return Err("Presence role must be host or join".into());}
        let bind=std::env::var("NEBBY_PRESENCE_BIND").unwrap_or_else(|_|if role=="host"{"0.0.0.0:27860".into()}else{"0.0.0.0:0".into()});
        let target=if role=="join"{Some(std::env::var("NEBBY_PRESENCE_PEER").map_err(|_|"Presence host IP missing")?.parse().map_err(|_|"Invalid presence host IP:port")?)}else{None};
        let room=std::env::var("NEBBY_PRESENCE_ROOM").unwrap_or_else(|_|"moon-room".into());
        Self::new(bind.parse().map_err(|_|"Invalid presence bind address")?,target,&room).map(Some).map_err(|e|format!("Presence socket: {e}"))
    }
    pub fn poll(&mut self,local:Pose)->io::Result<Pose>{
        let now=Instant::now();
        if self.received.is_some_and(|(_,_,_,time)|now.duration_since(time)>Duration::from_secs(3)) {self.received=None;self.target=self.join_target;}
        let mut b=[0u8;HEADER+CHUNK+1];
        for _ in 0..32 {
            let(n,from)=match self.socket.recv_from(&mut b){Ok(v)=>v,Err(e)if e.kind()==io::ErrorKind::WouldBlock=>break,Err(e)=>return Err(e)};
            if self.target.is_some_and(|target|target!=from)||n<HEADER||&b[..4]!=b"NBMP"||b[4]!=2||b[6]!=PARTS as u8||b[7]!=0||b[28..32]!=[0;4]||u64::from_le_bytes(b[8..16].try_into().unwrap())!=self.room{continue;}
            let part=b[5] as usize;if part>=PARTS||n!=HEADER+(SIZE-part*CHUNK).min(CHUNK){continue;}
            let session=u64::from_le_bytes(b[16..24].try_into().unwrap());let seq=u32::from_le_bytes(b[24..28].try_into().unwrap());
            if session==self.session{continue;}
            if let Some((old_session,old_seq,_,_))=self.received {if old_session!=session||(seq.wrapping_sub(old_seq)as i32)<=0{continue;}}
            if let Some(old)=self.pending.as_ref(){if old.from==from&&old.session==session&&old.seq!=seq&&(seq.wrapping_sub(old.seq)as i32)<=0{continue;}}
            if self.pending.as_ref().is_none_or(|p|p.from!=from||p.session!=session||p.seq!=seq){self.pending=Some(Pending{from,session,seq,mask:0,data:[0;SIZE]});}
            let p=self.pending.as_mut().unwrap();let start=part*CHUNK;p.data[start..start+n-HEADER].copy_from_slice(&b[HEADER..n]);p.mask|=1<<part;
            if p.mask==(1<<PARTS)-1 {
                if let Some(pose)=decode(&p.data){self.target=Some(from);self.received=Some((session,seq,pose,now));}
                self.pending=None;
            }
        }
        if local.valid()&&self.last_send.is_none_or(|t|now.duration_since(t)>=Duration::from_millis(50)) {
            if let Some(target)=self.target {
                let data=encode(&local);
                for part in 0..PARTS {let b=packet(self.room,self.session,self.seq,part,&data);match self.socket.send_to(&b,target){Ok(_)=>{},Err(e)if e.kind()==io::ErrorKind::WouldBlock=>break,Err(e)=>return Err(e)}}
                self.seq=self.seq.wrapping_add(1);self.last_send=Some(now);
            }
        }
        Ok(self.received.map_or(Pose::default(),|(_,_,p,_)|p))
    }
}
#[cfg(test)]mod tests{
    use super::*;
    #[test]fn rejects_bad_snapshots(){let p=Pose{active:1,x:3.,..Pose::default()};let mut b=encode(&p);assert_eq!(decode(&b).unwrap(),p);b[4..8].copy_from_slice(&f32::NAN.to_le_bytes());assert!(decode(&b).is_none());let mut p=p;p.joint_count=97;assert!(decode(&encode(&p)).is_none());assert_eq!(std::mem::size_of::<Pose>(),SIZE);}
    #[test]fn snapshots_are_atomic_and_reordered_fragments_work(){
        let mut host=Peer::new("127.0.0.1:0".parse().unwrap(),None,"parts").unwrap();
        let sender=UdpSocket::bind("127.0.0.1:0").unwrap();let mut pose=Pose{active:1,outfit_valid:1,model:2,joint_count:2,..Pose::default()};pose.outfit[10]=7;pose.joints[1][6]=0.5;
        let data=encode(&pose);let target=host.socket.local_addr().unwrap();
        for part in (1..PARTS).rev(){sender.send_to(&packet(room_hash("parts"),123,9,part,&data),target).unwrap();}
        assert_eq!(host.poll(Pose::default()).unwrap().active,0);
        sender.send_to(&packet(room_hash("parts"),123,9,0,&data),target).unwrap();assert_eq!(host.poll(Pose::default()).unwrap(),pose);
        let mut wrong=pose;wrong.x=900.;let data=encode(&wrong);
        for part in 0..PARTS{sender.send_to(&packet(room_hash("other"),123,10,part,&data),target).unwrap();sender.send_to(&packet(room_hash("parts"),123,8,part,&data),target).unwrap();}
        assert_eq!(host.poll(Pose::default()).unwrap(),pose);
    }
    #[test]fn two_peers_exchange_movement(){
        let mut host=Peer::new("127.0.0.1:0".parse().unwrap(),None,"test").unwrap();
        let mut join=Peer::new("127.0.0.1:0".parse().unwrap(),Some(host.socket.local_addr().unwrap()),"test").unwrap();
        let a=Pose{active:1,x:10.,z:20.,..Pose::default()};let b=Pose{active:1,x:80.,z:30.,..Pose::default()};
        join.poll(b).unwrap();assert_eq!(host.poll(a).unwrap(),b);assert_eq!(join.poll(b).unwrap(),a);
        let moved=Pose{x:85.,..b};join.last_send=None;join.poll(moved).unwrap();assert_eq!(host.poll(a).unwrap(),moved);
        let(_,_,p,_)=host.received.unwrap();host.received=Some((join.session,join.seq,p,Instant::now()-Duration::from_secs(4)));assert_eq!(host.poll(a).unwrap().active,0);
    }
}
