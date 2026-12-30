// Programs that try to get around the rules, each in a module of its own.

mod ret_param {  fn g(x:u32)->&u32{&x} } //! `x` cannot end here, because it is borrowed
mod ret_slice {  fn g()->&[u32]{ let a=[1u32,2]; &a } } //! `a` cannot end here, because it is borrowed
mod ret_struct {  struct H{r:&u32} fn g()->H{ let x=1u32; H{r:&x} } } //! `x` cannot end here, because it is borrowed
mod push_through {  struct L{r:&u32} fn set(l:&mut L,x:&u32){ l.r=x; } fn f(){ let y=1u32; let mut l=L{r:&y}; { let x=2u32; set(&mut l,&x); } let z=*l.r; } } //! a value that borrows cannot be stored behind a reference or 
mod replace_loop {  fn f(){ let y=1u32; let mut r=&y; for i in 0..2 { let x=i as u32; r=&x; } let z=*r; } } //! `x` cannot end here, because it is borrowed
mod break_uninit {  fn f(c:bool)->u32{ let x:u32; loop { if c {break;} x=1; break; } x } } //! `x` may have no value here
mod move_loop_break { struct Box { at: *mut u32 } impl Drop for Box { fn drop(&mut self) {} } fn new() -> Box { Box { at: 0usize as *mut u32 } } fn e(b:Box){} fn f(c:bool){ let b=new(); loop { e(b); if c {break;} } } } //! `b` may have been moved before
mod move_borrowed_arg { struct Box { at: *mut u32 } impl Drop for Box { fn drop(&mut self) {} } fn new() -> Box { Box { at: 0usize as *mut u32 } } fn e(a:&Box,b:Box){} fn f(){ let b=new(); e(&b,b); } } //! `b` cannot be moved, because it is borrowed
mod assign_in_args {  fn e(a:&u32,b:()){ } fn f(){ let mut x=1u32; e(&x,{ x=2; }); } } //! `x` cannot change, because it is borrowed
mod index_mut_two {  fn e(a:&mut u32,b:&mut u32){} fn f(){ let mut a=[1u32,2]; e(&mut a[0],&mut a[1]); } } //! `a` cannot change, because it is borrowed with &mut
mod deref_box_partial { struct Box { at: *mut u32 } impl Drop for Box { fn drop(&mut self) {} } fn new() -> Box { Box { at: 0usize as *mut u32 } } struct T{b:Box,n:u32} fn e(b:Box){} fn f(){ let t=T{b:new(),n:1}; let T{b,..}=t; e(b); let u=t.n; let v=&t; let w=v.b.at; } } //! `t` has no value here
mod enum_overwrite { enum Option<T> { Some(T), None } struct Box { at: *mut u32 } impl Drop for Box { fn drop(&mut self) {} } fn new() -> Box { Box { at: 0usize as *mut u32 } } fn f(){ let mut o=Option::Some(new()); match &o { Some(b)=>{ o=Option::None; let p=b.at; } None=>{} } } } //! `o` cannot change, because it is borrowed
mod static_mut_ref {  static X:u32=1; fn f(){ let r=&mut X; *r=2; } } //! this cannot change, because `it` is not mutable
mod const_oob {  const A:[u8;2]=[1,2]; const B:u8=A[2]; fn f()->u8{B} } //! this index is out of bounds
mod transmute_ptr {  fn f(p:*const u32)->&u32{ &*p } } //! reading through a pointer needs `#[unsafe(mem)]`
