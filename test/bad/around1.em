// Programs that try to get around the rules, each in a module of its own.

mod two_mut_copy {  fn f(){ let mut x=1u32; let a=&mut x; let b=a; *a=1; *b=2; } } //! `a` cannot change, because it is borrowed with &mut
mod copy_struct_mut {  #[derive(Copy)] struct M{r:&mut u32} } //! `copy_struct_mut::M` cannot be Copy, because one of its fiel
mod copy_struct_drop { struct Box { at: *mut u32 } impl Drop for Box { fn drop(&mut self) {} } #[derive(Copy)] struct M{r:Box} } //! `copy_struct_drop::M` cannot be Copy, because one of its fie
mod drop_order { struct Box { at: *mut u32 } impl Drop for Box { fn drop(&mut self) {} } fn new() -> Box { Box { at: 0usize as *mut u32 } } struct H{r:&Box} impl Drop for H{fn drop(&mut self){let p=self.r.at;}} fn f(){ let h; let b=new(); h=H{r:&b}; } } //! `b` cannot change, because it is borrowed
mod refine_ref {  type P=u8 where self<=100; fn f(){ let mut p:P=5; let r:&mut u8=&mut p; *r=200; } } //! expected `&mut u8`, but this is `&mut refine_ref::P`
mod refine_slice {  type P=u8 where self<=100; fn f(){ let mut p:[P;2]=[1,2]; let r:&mut [u8]=&mut p; r[0]=200; } } //! expected `&mut [u8]`, but this is `&mut [refine_slice::P; 2]
mod mut_from_shared {  fn f(x:&u32)->&mut u32{ &mut *x } } //! this cannot change, because `x` is not mutable
mod mut_in_shared {  struct M{r:&mut u32} fn f(m:&M){ *m.r=1; } } //! this cannot change, because `m` is not mutable
mod mut_out_shared {  struct M{r:&mut u32} fn f(m:&M)->&mut u32{ &mut *m.r } } //! this cannot change, because `m` is not mutable
mod move_mut_out_shared {  struct M{r:&mut u32} fn f(m:&M){ let r=m.r; *r=1; } } //! this cannot change, because `m` is not mutable
mod array_refs {  fn f(){ let mut x=1u32; let a=[&x,&x]; x=2; let y=*a[1]; } } //! `x` cannot change, because it is borrowed
mod tuple_refs {  fn f(){ let mut x=1u32; let a=(&x,1); x=2; let y=*a.0; } } //! `x` cannot change, because it is borrowed
mod opt_mut { enum Option<T> { Some(T), None } fn g(x:&mut u32)->Option<&mut u32>{Option::Some(x)} fn f(){ let mut x=1u32; let a=g(&mut x); let b=g(&mut x); match a {Some(r)=>*r=1,None=>{}} } } //! `x` cannot change, because it is borrowed with &mut
mod nested_fn {  struct S{a:u32} impl S{ fn get(&mut self)->&mut u32{&mut self.a} } fn f(){ let mut s=S{a:1}; let r=s.get(); s.a=2; *r=1; } } //! `s` cannot change, because it is borrowed with &mut
mod recursion {  fn g(a:&u32,n:u32)->&u32{ if n==0 {a} else {g(a,n-1)} } fn f(){ let mut x=1u32; let r=g(&x,3); x=2; let y=*r; } } //! `x` cannot change, because it is borrowed
