/- Check.lean - The checker.

   Part of the Melo project, under the MIT License.
   SPDX-License-Identifier: MIT -/

import Melo.Machine

/-! The checker: it reads what the compiler claims for the start of each block, and looks whether
this fits. It searches nothing, and so is short. Sets of locals and of loans are numbers, with a bit
for each. -/

namespace Melo

/-- What the compiler claims for the start of a block: the loans of each local, who is read later,
and which places may have no value. -/
structure Claim where
  rows : Array Nat
  live : Nat
  void : List (Nat × Path)

/-- What the checker knows between two operations. `pool` has the loans of what a call got. -/
structure Known where
  rows : Array Nat
  pool : Nat
  void : List (Nat × Path)

def row (r : Array Nat) (x : Nat) : Nat := r[x]?.getD 0

def within (a b : Nat) : Bool := a &&& b == a

/-- All loans of the locals in `live`. -/
def union (r : Array Nat) (live : Nat) : Nat :=
  (List.range r.size).foldl (fun u x => u ||| if live.testBit x then row r x else 0) 0

/-- No local in `live` has a loan that `f` holds for. -/
def free (t : Array Loan) (r : Array Nat) (live : Nat) (f : Loan → Bool) : Bool :=
  let u := union r live
  (List.range t.size).all fun l =>
    match t[l]? with
    | some n => !(f n) || !(u.testBit l)
    | none => true

/-- An access to `p` is one to what the loan is of. -/
def touches (w : Bool) (p : Place) (n : Loan) : Bool :=
  (w || n.excl) && n.place.base == p.base &&
    match p.deref, n.place.deref with
    | none, none => meets p.path n.place.path
    | some (_, q), some (_, o) => p.path == n.place.path && meets q o
    | _, _ => false

/-- The loan goes through a `&mut` in `x.p`. -/
def through (x : Nat) (p : Path) (n : Loan) : Bool :=
  n.place.base == x && meets p n.place.path &&
    match n.place.deref with
    | some (m, _) => m
    | none => false

/-- The loans that go through `x`. -/
def loansBy (t : Array Loan) (x : Nat) : Nat :=
  (List.range t.size).foldl (fun u l => u ||| bit l) 0
where
  bit (l : Nat) : Nat :=
    match t[l]? with
    | some n => if n.place.base == x && n.place.deref.isSome then 1 <<< l else 0
    | none => 0

/-- Remove the loans `m` from `a`. -/
def cut (a m : Nat) : Nat := a ^^^ (a &&& m)

def join (r : Array Nat) (d v : Nat) : Array Nat := r.setIfInBounds d (row r d ||| v)

/-- Who is read before the operation. -/
def Op.before (o : Op) (live : Nat) : Nat :=
  match o with
  | .look _ p | .borrow _ p _ _ => if p.deref.isSome then live ||| 1 <<< p.base else live
  | .copy x _ _ | .move x _ _ | .hand x | .limit x _ => live ||| 1 <<< x
  | .clear x => cut live (1 <<< x)
  | _ => live

/-- What is known after the operation. -/
def Op.after (t : Array Loan) (o : Op) (k : Known) : Known :=
  match o with
  | .copy x _ d | .move x _ d => { k with rows := join k.rows d (row k.rows x), pool := 0 }
  | .borrow _ p l d =>
    let v := if p.deref.isSome then row k.rows p.base else 0
    { k with rows := join k.rows d (1 <<< l ||| v), pool := 0 }
  | .clear x => 
    { k with rows := (k.rows.map (cut · (loansBy t x))).setIfInBounds x 0, pool := 0 }
  | .hand x => { k with rows := k.rows.setIfInBounds x 0, pool := row k.rows x }
  | .give d => { k with rows := join k.rows d k.pool }
  | .outer d l => { k with rows := join k.rows d (1 <<< l) }
  | .void x p => { k with void := (x, p) :: k.void, pool := 0 }
  | .fill x p =>
    { k with
      void := k.void.filter fun (y, q) => !(y == x && p.isPrefixOf q && !p.contains .any)
      pool := 0 }
  | _ => { k with pool := 0 }

/-- Whether the operation is right, if `live` are read after it. -/
def Op.fine (t : Array Loan) (o : Op) (k : Known) (live : Nat) : Bool :=
  match o with
  | .look w p => free t k.rows live (touches w p) && legal w p
  | .borrow w p l d =>
    free t k.rows live (touches w p) && legal w p && t[l]? == some ⟨p, w, false⟩ && d < k.rows.size
  | .outer d l => d < k.rows.size && match t[l]? with
    | some n => n.outer && n.place.deref.isNone
    | none => false
  | .limit x ls => (List.range t.size).all fun l => !((row k.rows x).testBit l) ||
      ls.contains l || match t[l]? with
        | some n => !n.outer
        | none => false
  | .copy _ _ d | .give d => d < k.rows.size
  | .move x p d =>
    free t k.rows (o.before live) (through x p) && d < k.rows.size && d != x
  | .hand x => free t k.rows (o.before live) (through x [])
  | .need x p => k.void.all fun (y, q) => !(y == x && meets p q)
  | _ => true
where
  /-- Nobody writes through a shared reference. -/
  legal (w : Bool) (p : Place) : Bool :=
    match p.deref with
    | some (m, _) => !w || m
    | none => true

/-- What is known at the end of a block fits the claim for one that follows. -/
def fits (k : Known) (c : Claim) : Bool :=
  (List.range k.rows.size).all (fun x =>
    !(c.live.testBit x) || within (row k.rows x) (row c.rows x)) &&
  k.void.all (c.void.contains ·)

def liveAt (cs : Array Claim) (i : Nat) : Nat :=
  match cs[i]? with
  | some c => c.live
  | none => 0

/-- Check operations, and return who is read before them. -/
def walk (t : Array Loan) (cs : Array Claim) (next : List Nat) : List Op → Known → Option Nat
  | [], k =>
    if next.all fun i => match cs[i]? with
      | some c => fits k c
      | none => false
    then some (next.foldl (fun u i => u ||| liveAt cs i) 0)
    else none
  | o :: ops, k =>
    match walk t cs next ops (o.after t k) with
    | some live => if o.fine t k live then some (o.before live) else none
    | none => none

def checkBlock (t : Array Loan) (cs : Array Claim) (b : Block) (c : Claim) : Bool :=
  match walk t cs b.next b.ops ⟨c.rows, 0, c.void⟩ with
  | some live => within live c.live
  | none => false

/-- Check a function with the loans `t` and the claims `cs`. -/
def check (p : Program) (t : Array Loan) (cs : Array Claim) : Bool :=
  (List.range p.size).all fun i =>
    match p[i]?, cs[i]? with
    | some b, some c => checkBlock t cs b c
    | _, _ => false

end Melo
