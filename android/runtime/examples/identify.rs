fn main(){
    let path=std::env::args().nth(1).expect("dump path");
    let entry=nebby_android_runtime::library::identify(std::path::Path::new(&path)).expect("supported dump");
    println!("{} {} {}",entry.title_id,entry.region,entry.revision);
}
