//! Checked single-page primitive access, with caller-owned slow cross-page path.
//! Original Nebby code; page permissions are encoded by null table entries.
#[inline]
fn pointer<const N:usize>(table:&[*mut u8],address:u32)->Option<*mut u8>{
    let offset=(address&4095)as usize;
    if N==0||N>4096-offset{return None;}
    let base=*table.get((address>>12)as usize)?;
    if base.is_null(){return None;}
    // The page-table contract supplies a complete live 4096-byte backing page.
    Some(unsafe{base.add(offset)})
}
/// # Safety
/// Every non-null table entry must name a live, readable 4096-byte page.
#[inline]
pub unsafe fn read<const N:usize>(table:&[*mut u8],address:u32)->Option<[u8;N]>{
    let p=pointer::<N>(table,address)?;
    Some(unsafe{std::ptr::read_unaligned(p.cast::<[u8;N]>())})
}
/// # Safety
/// Non-null entries must name writable pages exclusively owned by the caller.
#[inline]
pub unsafe fn write<const N:usize>(table:&[*mut u8],address:u32,value:&[u8;N])->bool{
    let Some(p)=pointer::<N>(table,address)else{return false;};
    unsafe{std::ptr::write_unaligned(p.cast::<[u8;N]>(),*value);}true
}
#[cfg(test)]mod tests{
    use super::*;
    fn check<const N:usize>(){
        let mut bytes=vec![0u8;8192];for(i,b)in bytes.iter_mut().enumerate(){*b=(i%251)as u8;}
        let table=[bytes.as_mut_ptr(),unsafe{bytes.as_mut_ptr().add(4096)}];
        for address in 0..8192u32{
            let result=unsafe{read::<N>(&table,address)};
            if N<=4096-(address as usize&4095){assert_eq!(result.unwrap().as_slice(),&bytes[address as usize..address as usize+N]);}
            else{assert!(result.is_none());}
        }
        let before=bytes.clone();let null=[std::ptr::null_mut();2];
        assert!(unsafe{read::<N>(&null,1)}.is_none());
        assert!(!unsafe{write::<N>(&null,1,&[99;N])});assert_eq!(bytes,before);
        assert!(unsafe{write::<N>(&table,7,&[99;N])});assert_eq!(&bytes[7..7+N],&[99;N]);
        assert!(!unsafe{write::<N>(&table,8192,&[99;N])});
        if N>1{assert!(!unsafe{write::<N>(&table,4095,&[99;N])});}
    }
    #[test]fn all_offsets_and_widths(){check::<1>();check::<2>();check::<4>();}
    #[test]fn overflow_last_page_and_replaced_permissions(){
        let mut bytes=vec![0u8;4096];let mut table=vec![std::ptr::null_mut();1<<20];
        table[0xfffff]=bytes.as_mut_ptr();
        assert!(unsafe{write::<4>(&table,0xffff_fffc,&[1,2,3,4])});
        assert_eq!(unsafe{read::<4>(&table,0xffff_fffc)},Some([1,2,3,4]));
        assert!(unsafe{read::<4>(&table,0xffff_fffd)}.is_none());
        table[0xfffff]=std::ptr::null_mut();assert!(unsafe{read::<1>(&table,0xffff_ffff)}.is_none());
    }
}
