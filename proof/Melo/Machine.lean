/- Machine.lean - What a function does with references.

   Part of the Melo project, under the MIT License.
   SPDX-License-Identifier: MIT -/

import Melo.Path

/-! The machine: what a function does with references.

Numbers and texts are left out, as they decide nothing here, and a branch can go either way. Each
reference has the memory that it points to and the references that it was made through. An access to
memory breaks all references to it that the access did not go through, if it writes or if they are
`&mut`. A program is wrong if it uses a broken reference. -/

namespace Melo

/-- Memory: that of a local, or some of the caller or behind a pointer. -/
inductive Region
  | loc (x : Nat)
  | out (n : Nat)
  deriving DecidableEq, Repr

/-- `x.path`, or with `deref` `(*x.path).rest`, through a `&mut` if the flag is set. -/
structure Place where
  base : Nat
  path : Path
  deref : Option (Bool × Path)
  deriving DecidableEq, Repr

/-- What a `&` in the program borrows, or with `outer` what somebody else has lent. -/
structure Loan where
  place : Place
  excl : Bool
  outer : Bool
  deriving DecidableEq, Repr

/-- A reference: where it points, whether it is a `&mut`, its number followed by those it was made
through, and the loan that made it. -/
structure Ref where
  reg : Region
  path : Path
  excl : Bool
  chain : List Nat
  lab : Option Nat

structure State where
  /-- The number of the next reference. -/
  next : Nat
  ref : Nat → Ref
  /-- `held x p i`: the local `x` has the reference `i` at `p`. -/
  held : Nat → Path → Nat → Prop
  broken : Nat → Prop
  /-- What a call got, and the first number that it can give to a new reference. -/
  pool : Nat → Prop
  start : Nat
  /-- The places without a value. -/
  void : Nat → Path → Prop

inductive Op
  /-- Read the place, or with `true` change, drop or end it. -/
  | look (w : Bool) (p : Place)
  /-- Copy the shared references in `x.p` to `d`. -/
  | copy (x : Nat) (p : Path) (d : Nat)
  /-- Move the references in `x.p` to `d`. -/
  | move (x : Nat) (p : Path) (d : Nat)
  /-- Make a reference to the place, which is loan `l`, in `d`. -/
  | borrow (w : Bool) (p : Place) (l : Nat) (d : Nat)
  /-- Put references to memory of others, which are of loan `l`, in `d`. -/
  | outer (d l : Nat)
  /-- `x` has no references any more. -/
  | clear (x : Nat)
  /-- Give the references of `x` to a function. -/
  | hand (x : Nat)
  /-- Put references that the function made of these in `d`. -/
  | give (d : Nat)
  /-- Of the loans of others, `x` can only have those in `ls`. -/
  | limit (x : Nat) (ls : List Nat)
  /-- `x.p` needs a value, loses it, or gets one. -/
  | need (x : Nat) (p : Path)
  | void (x : Nat) (p : Path)
  | fill (x : Nat) (p : Path)
  deriving Repr

def set {α : Type} (f : Nat → α) (i : Nat) (v : α) : Nat → α := fun j => if j = i then v else f j

/-- The place is this memory, reached through the references `c`. -/
def At (s : State) (p : Place) (r : Region) (a : Path) (c : List Nat) : Prop :=
  match p.deref with
  | none => r = .loc p.base ∧ a = p.path ∧ c = []
  | some (m, q) => ∃ i, s.held p.base p.path i ∧ (s.ref i).excl = m ∧
      r = (s.ref i).reg ∧ a = (s.ref i).path ++ q ∧ c = (s.ref i).chain

/-- An access to this memory breaks the reference `j`. -/
def Hits (s : State) (w : Bool) (r : Region) (a : Path) (c : List Nat) (j : Nat) : Prop :=
  j < s.next ∧ (s.ref j).reg = r ∧ meets a (s.ref j).path = true ∧
    (w = true ∨ (s.ref j).excl = true) ∧ j ∉ c

/-- Whoever gets a `&mut` may write through it at once. -/
def Taken (s : State) (S : Path → Nat → Prop) (j : Nat) : Prop :=
  ∃ p i, S p i ∧ (s.ref i).excl = true ∧
    Hits s true (s.ref i).reg (s.ref i).path (s.ref i).chain j

def State.break (s : State) (B : Nat → Prop) : State :=
  { s with broken := fun j => s.broken j ∨ B j, pool := fun _ => False }

/-- Add the reference `r` to `d`, at `p`. -/
def State.add (s : State) (r : Ref) (d : Nat) (p : Path) : State :=
  { s with
    next := s.next + 1
    ref := set s.ref s.next r
    held := fun x q i => s.held x q i ∨ (x = d ∧ q = p ∧ i = s.next) }

def State.free (s : State) : State := { s with pool := fun _ => False }

inductive Act : Op → State → State → Prop
  | look {s w p r a c} : At s p r a c →
      Act (.look w p) s (s.break (Hits s w r a c))
  | copy {s x p d} (S : Path → Nat → Prop) (g : Path → Nat → Path) :
      (∀ q i, S q i → s.held x q i ∧ (s.ref i).excl = false) →
      Act (.copy x p d) s { s.free with
        held := fun y q i => s.held y q i ∨ (y = d ∧ ∃ o, S o i ∧ q = g o i) }
  | move {s x p d} (S : Path → Nat → Prop) (g : Path → Nat → Path) :
      (∀ q i, S q i → s.held x q i ∧ meets p q = true) →
      Act (.move x p d) s { s.break (Taken s S) with
        held := fun y q i => (s.held y q i ∧ ¬ (y = x ∧ S q i)) ∨ (y = d ∧ ∃ o, S o i ∧ q = g o i) }
  | borrow {s w p l d r a c} (q : Path) : At s p r a c →
      Act (.borrow w p l d) s ((s.break (Hits s w r a c)).add ⟨r, a, w, s.next :: c, some l⟩ d q)
  | outer {s d l} (q a : Path) (w : Bool) :
      Act (.outer d l) s (s.free.add ⟨.out s.next, a, w, [s.next], some l⟩ d q)
  | clear {s x} :
      Act (.clear x) s { s.free with held := fun y q i => y ≠ x ∧ s.held y q i }
  | hand {s x} :
      Act (.hand x) s { s.break (Taken s (s.held x)) with
        held := fun y q i => y ≠ x ∧ s.held y q i
        pool := fun i => ∃ q, s.held x q i
        start := s.next }
  /- What a function gives does not contradict itself: this is what its own check is for. -/
  | give {s d i} (q a : Path) (w : Bool) : s.pool i → (w = true → (s.ref i).excl = true) →
      (∀ j, s.start ≤ j → j < s.next → ¬ s.broken j → (s.ref j).reg = (s.ref i).reg →
        meets ((s.ref i).path ++ a) (s.ref j).path = true → w = false ∧ (s.ref j).excl = false) →
      Act (.give d) s
        (s.add ⟨(s.ref i).reg, (s.ref i).path ++ a, w, s.next :: (s.ref i).chain, none⟩ d q)
  | limit {s x ls} : Act (.limit x ls) s s.free
  | need {s x p} : Act (.need x p) s s.free
  | void {s x p} : Act (.void x p) s { s.free with
      void := fun y q => s.void y q ∨ (y = x ∧ q = p) }
  | fill {s x p} : Act (.fill x p) s { s.free with
      void := fun y q => s.void y q ∧ ¬ (y = x ∧ p.isPrefixOf q = true ∧ .any ∉ p) }

/-- These make any number of references. -/
def Op.repeats : Op → Bool
  | .outer _ _ | .give _ => true
  | _ => false

structure Block where
  ops : List Op
  next : List Nat

abbrev Program := Array Block

/-- What is left of the block, those that can follow, and the state. -/
structure Config where
  ops : List Op
  next : List Nat
  state : State

inductive Go (p : Program) : Config → Config → Prop
  | act {o ops n s t} : Act o s t → Go p ⟨o :: ops, n, s⟩ ⟨ops, n, t⟩
  | again {o ops n s t} : o.repeats = true → Act o s t → Go p ⟨o :: ops, n, s⟩ ⟨o :: ops, n, t⟩
  | skip {o ops n s} : o.repeats = true → Go p ⟨o :: ops, n, s⟩ ⟨ops, n, s⟩
  | jump {n s i} {b : Block} : i ∈ n → p[i]? = some b → Go p ⟨[], n, s⟩ ⟨b.ops, b.next, s.free⟩

/-- Nothing is borrowed at the start of a function. -/
def State.first : State where
  next := 0
  ref := fun _ => ⟨.out 0, [], false, [], none⟩
  held := fun _ _ _ => False
  broken := fun _ => False
  pool := fun _ => False
  start := 0
  void := fun _ _ => False

inductive Reach (p : Program) : Config → Prop
  | first {b : Block} : p[0]? = some b → Reach p ⟨b.ops, b.next, .first⟩
  | go {c d} : Reach p c → Go p c d → Reach p d

/-- The operation uses the reference `i`. -/
def Uses (s : State) : Op → Nat → Prop
  | .look _ p, i | .borrow _ p _ _, i => p.deref.isSome = true ∧ s.held p.base p.path i
  | .copy x _ _, i | .move x _ _, i | .hand x, i | .limit x _, i => ∃ q, s.held x q i
  | _, _ => False

/-- The operation needs a value where there is none. -/
def Lacks (s : State) : Op → Prop
  | .need x p => ∃ q, s.void x q ∧ meets p q = true
  | _ => False

/-- The operation finds a reference to memory of others that nobody has announced. -/
def Hides (s : State) : Op → Prop
  | .limit x ls => ∃ q i j n l, s.held x q i ∧ j ∈ (s.ref i).chain ∧ (s.ref j).reg = .out n ∧
      (s.ref j).chain = [j] ∧ (s.ref j).lab = some l ∧ l ∉ ls
  | _ => False

/-- What must never happen. -/
def Wrong (c : Config) : Prop :=
  ∃ o ops, c.ops = o :: ops ∧ ((∃ i, Uses c.state o i ∧ c.state.broken i) ∨
    Lacks c.state o ∨ Hides c.state o)

end Melo
