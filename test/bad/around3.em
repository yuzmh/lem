// Programs that try to get around the rules, each in a module of its own.

mod safe_ptr_method {  fn f(p:*mut u32){ p.write(1); } } //! writing through a pointer needs `#[unsafe(mem)]`
mod int_to_ref {  fn f()->&u32{ 5usize as &u32 } } //! a `usize` cannot become a `&u32`
mod bool_from_int {  fn f(x:u8)->bool{ x as bool } } //! a `u8` cannot become a `bool`
mod enum_from_int {  #[derive(Copy)] enum E{A,B} fn f(x:u8)->E{ x as E } } //! a `u8` cannot become a `enum_from_int::E`
mod slice_len_wrong {  fn f(p:*const u8)->&[u8]{ slice_of(p,10) } } //! making a slice of a pointer needs `#[unsafe(mem)]`
mod inv_literal_mut {  #[inv(self.a<self.b)] struct S{a:u32,b:u32} fn f(){ let mut s=S{a:1,b:2}; let S{a,..}=&mut s; *a=9; } } //! `a` is part of an invariant, so nobody can borrow it with &m
mod inv_match_mut {  #[inv(self.a<self.b)] struct S{a:u32,b:u32} fn f(s:&mut S){ match s { S{a,b}=>*a=9 } } } //! `a` is part of an invariant, so nobody can borrow it with &m
mod refine_generic {  type P=u8 where self<=100; fn set<T:Copy>(p:&mut T,v:T){ *p=v; } fn f(){ let mut p:P=5; set::<u8>(&mut p,200); } } //! expected `&mut u8`, but this is `&mut refine_generic::P`
mod drop_call { struct Box { at: *mut u32 } impl Drop for Box { fn drop(&mut self) {} } fn new() -> Box { Box { at: 0usize as *mut u32 } } fn f(){ let mut b=new(); b.drop(); } } //! values are dropped at the end of their scope
mod huge_array {  fn f(){ let a=[0u8; 18446744073709551615]; } } //! `[u8; 18446744073709551615]` has more than 2 GB
mod self_ref { enum Option<T> { Some(T), None } struct S{a:u32,r:Option<&u32>} fn f(){ let mut s=S{a:1,r:Option::None}; s.r=Option::Some(&s.a); let t=s; match t.r { Some(x)=>assert!(*x==1), None=>{} } } } //! `s` cannot be moved, because it is borrowed
mod cond_borrow {  fn f(c:bool){ let mut x=1u32; let mut y=2u32; let r=if c {&mut x} else {&mut y}; y=3; *r=1; } } //! `y` cannot change, because it is borrowed with &mut
mod while_let { enum Option<T> { Some(T), None } fn n(x:&mut u32)->Option<&mut u32>{Option::Some(x)} fn f(){ let mut x=1u32; let mut k=&mut x; while let Some(r)=n(&mut *k){ let q=&mut *k; *q=1; *r=2; } } } //! `k` cannot change, because it is borrowed with &mut
mod guard_mut { enum Option<T> { Some(T), None } fn f(o:&mut Option<u32>){ match o { Some(x) if {*x=1; true} => {o_(o); *x=3;} _=>{} } } fn o_(o:&mut Option<u32>){ *o=Option::None; } } //! `o` cannot change, because it is borrowed with &mut
mod trait_pre_call {  trait A{ fn a(&self,x:u32)->u32; } struct Z{} impl A for Z{ #[pre(x!=0)] fn a(&self,x:u32)->u32{1/x} } fn k<T:A>(t:&T)->u32{ t.a(0) } fn l(){ k(&Z{}); } } //! this call breaks a condition of the function
