// Programs that try to get around the rules, each in a module of its own.

mod trait_unsafe_call {  trait B{ fn b(&self,x:*const u32)->u32; } struct Z{} impl B for Z{ #[unsafe(mem)] fn b(&self,x:*const u32)->u32{ #[unsafe(mem)] *x} } fn m<T:B>(t:&T)->u32{ t.b(0usize as *const u32) } fn n(){ m(&Z{}); } } //! calling `b` needs `#[unsafe(mem)]`
mod generic_body {  fn k<T>(t:&T)->u8{ 200u8+100 } fn l(){ k(&1u8); } } //! this overflows
mod match_mut_out {  struct M{r:&mut u32} fn f(m:&M){ match m.r { r=>*r=1 } } } //! this cannot change, because `m` is not mutable
mod let_mut_out {  struct M{r:&mut u32} fn f(m:&M){ let M{r}=m; **r=1; } } //! this cannot change, because `r` is not mutable
mod move_behind { struct Box { at: *mut u32 } impl Drop for Box { fn drop(&mut self) {} } struct M{b:Box} fn e(b:Box){} fn f(m:&M){ let M{b}=*m; e(b); } } //! a `move_behind::M` cannot be moved out of what contains it; 
mod move_behind2 { enum Option<T> { Some(T), None } struct Box { at: *mut u32 } impl Drop for Box { fn drop(&mut self) {} } fn e(b:Box){} fn f(m:&Option<Box>){ match *m { Some(b)=>e(b), None=>{} } } } //! a `move_behind2::Option<move_behind2::Box>` cannot be moved 
mod read_in_call {  struct Big{a:[u64;9]} fn e(a:&mut [u64;9],b:[u64;9]){ } fn f(){ let mut x=[1u64;9]; e(&mut x,x); } } //! `x` cannot be read, because it is borrowed with &mut
mod inv_deref {  #[inv(*self.r<5)] struct S{r:&mut u32} fn f(){ let mut x=1u32; let s=S{r:&mut x}; let q=s.r; *q=9; } } //! `r` is part of an invariant, so nobody can borrow it with &m
mod inv_method {  #[inv(self.a.v<5)] struct S{a:V} struct V{v:u32} impl V{fn set(&mut self){self.v=9;}} fn f(){ let mut s=S{a:V{v:1}}; s.a.set(); } } //! `a` is part of an invariant, so nobody can borrow it with &m
mod inv_for {  #[inv(self.a[0]<5)] struct S{a:[u32;2]} fn f(){ let mut s=S{a:[1,2]}; for x in &mut s.a { *x=9; } } } //! `a` is part of an invariant, so nobody can borrow it with &m
mod glue_ref {  struct H{r:&u32} impl Drop for H{fn drop(&mut self){assert!(*self.r==1);}} fn mk(x:&u32)->H{H{r:x}} fn f(){ let mut x=1u32; let h=mk(&x); x=2; } } //! `x` cannot change, because it is borrowed
mod no_panic_generic {  fn k<T>(t:&T,x:u32)->u32{ 1/x } #[no_panic] fn l(x:u32){ k(&1u8,x); } } //! `no_panic_generic::l` may end the program
