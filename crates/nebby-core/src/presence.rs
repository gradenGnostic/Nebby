//! Two-peer LAN presence preferences; no game-memory addresses.
use serde::{Deserialize, Serialize};
use std::{collections::BTreeMap,net::{IpAddr,SocketAddr}};
pub const MOD_ID:&str="overworld-presence";
#[derive(Clone,Debug,Serialize,Deserialize)]
#[serde(default)]
pub struct Settings { pub host:bool,pub port:u16,pub peer:String,pub room:String }
impl Default for Settings {
    fn default()->Self{Self{host:true,port:27860,peer:"127.0.0.1:27860".into(),room:"moon-room".into()}}
}
impl Settings {
    pub fn environment(&self)->Result<BTreeMap<String,String>,String>{
        if self.host&&self.port==0{return Err("Presence host port must be 1–65535".into());}
        if self.room.is_empty()||self.room.len()>64||self.room.chars().any(char::is_control){return Err("Room must contain 1–64 printable bytes".into());}
        let peer:Option<SocketAddr>=if self.host{None}else{Some(self.peer.parse().map_err(|_|"Enter the host's IP:port (for example 192.168.1.20:27860)")?)};
        if peer.is_some_and(|peer|peer.port()==0||peer.ip().is_unspecified()||peer.ip().is_multicast()||peer.ip()==IpAddr::V4(std::net::Ipv4Addr::BROADCAST)){return Err("Presence peer must be one host IP and a nonzero port".into());}
        Ok([
            ("NEBBY_PRESENCE_ENABLED","1".into()),
            ("NEBBY_PRESENCE_ROLE",if self.host{"host"}else{"join"}.into()),
            ("NEBBY_PRESENCE_BIND",if self.host{format!("0.0.0.0:{}",self.port)}else if peer.is_some_and(|p|p.is_ipv6()){"[::]:0".into()}else{"0.0.0.0:0".into()}),
            ("NEBBY_PRESENCE_PEER",self.peer.clone()),
            ("NEBBY_PRESENCE_ROOM",self.room.clone()),
        ].into_iter().map(|(k,v)|(k.into(),v)).collect())
    }
}
#[cfg(test)]mod tests{
    use super::*;
    #[test]fn validates_peer_and_room(){let mut s=Settings::default();assert!(s.environment().is_ok());s.peer="0.0.0.0:0".into();assert!(s.environment().is_ok());s.host=false;assert!(s.environment().is_err());s.peer="192.168.1.5:27860".into();s.room="\n".into();assert!(s.environment().is_err());}
}
