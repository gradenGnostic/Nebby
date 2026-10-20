//! Production native service objects mapped into the process handle namespace.
//! Donor object identity is retained across repeated IPC replies.
use super::router::{ServiceRouter,ServiceMemory};
use crate::{kernel::{KObject,Mutex,ResetType,ObjectId},scheduler::{NativeScheduler,ExecutionContext}};
use std::collections::HashMap;
pub struct ServiceObjects {
    pub router:ServiceRouter,
    mirrors:HashMap<u32,ObjectId>,
    y2r_event:Option<ObjectId>,
    apt_parameter:Option<ObjectId>,
    // Pre-created guest handle for the synthesized shared-font block returned
    // by APT GetSharedFont (0x44). Set by titles whose backend has no font
    // service yet; titles with a real implementation leave this unset and
    // dispatch to the backend as before.
    font:Option<u32>,
}
impl ServiceObjects {
    pub fn new(router:ServiceRouter)->Self{Self{router,mirrors:HashMap::new(),y2r_event:None,apt_parameter:None,font:None}}
    pub fn set_shared_font(&mut self,handle:u32){self.font=Some(handle);}
    pub fn dispatch<C:ExecutionContext,R,M:ServiceMemory>(&mut self,service:u32,words:&mut[u32;64],memory:&mut M,static_table:u32,kernel:&mut NativeScheduler<C,R>)->Result<(),String>{
        let command=(words[0]>>16)as u16;
        let request_header=crate::ipc::message::Header(words[0]);
        let request_words=(1+request_header.normal_params()+request_header.translate_params()).min(64)as usize;
        let request=*words;
        if service==2&&command==0x44{
            if let Some(handle)=self.font{
                // Exact Zakuro GetSharedFont shape: Header::new(0x44,2,2),
                // result, mapped address, handles descriptor, block handle.
                words[0]=0x00440082;words[1]=0;words[2]=0x10001000;words[3]=0;words[4]=handle;words[5]=0;
                return Ok(());
            }
        }
        let result=self.router.dispatch(service,words,memory,static_table);
        if result<0{return Err(format!("native service {service} rejected command {command:04x}: {result}; request={:08x?}",&request[..request_words]));}
        if service==2||service==3 {
            let slots:&[usize]=match(service,command){(2,1)=>&[5],(2,2)=>&[3,4],(2,13|14) if words[1]==0&&words[6]!=0=>&[6],(3,15)=>&[3],_=>&[]};
            for &slot in slots {
                let native=words[slot];let identity=self.router.object_identity(native)?;
                let object=if let Some(&object)=self.mirrors.get(&identity){object}else{
                    let metadata=self.router.object(native).map_err(|error|format!("native object {native:08x}: {error}"))?;
                    let object=match metadata[0]{
                        0=>{let(object,handle)=kernel.create_event(ResetType::OneShot,"native service event");if metadata[1]>0{kernel.signal_event(object);}kernel.objects.add_ref(object);kernel.handles.close(&mut kernel.objects,handle);object},
                        1=>{let object=kernel.objects.insert(KObject::Mutex(Mutex::new("native service lock")));kernel.objects.add_ref(object);object},
                        3=>{let size=metadata[2];if size==0||size>0x600000||size&0xfff!=0{return Err("invalid native applet shared-memory size".into());}let paddr=memory.allocate_shared(size).ok_or("native applet backing allocation failed")?;let object=kernel.objects.insert(KObject::SharedMemory(crate::kernel::SharedMemory{name:"native applet capture".into(),address:0,size,paddr,mapped_at:None}));kernel.objects.add_ref(object);object},
                        kind=>return Err(format!("unsupported native service object kind {kind}")),
                    };
                    self.mirrors.insert(identity,object);object
                };
                words[slot]=kernel.handles.create(&mut kernel.objects,object,"native service object");
                if service==3{self.y2r_event=Some(object);}
                if service==2&&command==2&&slot==4{self.apt_parameter=Some(object);}
            }
        }
        if service==2&&matches!(command,12|30)&&words[1]==0{if let Some(object)=self.apt_parameter{kernel.signal_event(object);}}
        if service==3&&words[1]==0 {
            if let Some(object)=self.y2r_event{
                match command{0x26=>kernel.signal_event(object),0x2b=>kernel.clear_event(object),_=>{}}
            }
        }
        let header=crate::ipc::message::Header(words[0]);
        if 1+header.normal_params()+header.translate_params()>64{return Err("native service reply exceeds IPC buffer".into());}
        Ok(())
    }
}
