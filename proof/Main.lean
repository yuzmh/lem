/- Main.lean - Checks what `melo check -p` wrote.

   Part of the Melo project, under the MIT License.
   SPDX-License-Identifier: MIT -/

import Melo.Safe

/-! `audit FILE...` reads what `melo check -p FILE` wrote, and checks each function with the proven
checker. Reading is not proven, but a mistake in it changes what is checked for all to see. -/

open Melo

structure Body where
  name : String
  locals : Nat := 0
  loans : Array Loan := #[]
  blocks : Array Block := #[]
  claims : Array Claim := #[]

def number (s : String) : Except String Nat :=
  match s.toNat? with
  | some n => .ok n
  | none => .error s!"`{s}` is no number"

def steps (s : String) : Except String Path :=
  ((s.splitOn ".").filter (· != "")).mapM fun x =>
    if x == "?" then .ok .any else .fld <$> number x

/-- `3.0.1`: a local and steps. -/
def spot (s : String) : Except String (Nat × Path) := do
  match s.splitOn "." with
  | x :: rest => return (← number x, ← steps (".".intercalate rest))
  | [] => .error "a place is missing"

/-- The same, or with `*` or `!` what is behind a `&` or a `&mut` there. -/
def place (s : String) : Except String Place := do
  let behind (c : String) (m : Bool) : Except String Place := do
    match s.splitOn c with
    | [a, b] =>
      let (x, p) ← spot a
      return ⟨x, p, some (m, ← steps b)⟩
    | _ => .error s!"`{s}` is no place"
  if s.contains '!' then behind "!" true
  else if s.contains '*' then behind "*" false
  else
    let (x, p) ← spot s
    return ⟨x, p, none⟩

def write (s : String) : Except String Bool :=
  if s == "w" then .ok true else if s == "r" then .ok false else .error s!"`{s}` is no access"

def bits (xs : List String) : Except String Nat :=
  xs.foldlM (fun u x => return u ||| 1 <<< (← number x)) 0

def operation : List String → Except String (Option Op)
  | ["look", w, p] => return some (.look (← write w) (← place p))
  | ["copy", p, d] => do
    let (x, q) ← spot p
    return some (.copy x q (← number d))
  | ["move", p, d] => do
    let (x, q) ← spot p
    return some (.move x q (← number d))
  | ["borrow", w, p, l, d] =>
    return some (.borrow (← write w) (← place p) (← number l) (← number d))
  | ["outer", d, l] => return some (.outer (← number d) (← number l))
  | ["clear", x] => return some (.clear (← number x))
  | ["hand", x] => return some (.hand (← number x))
  | ["give", d] => return some (.give (← number d))
  | "limit" :: x :: ls => return some (.limit (← number x) (← ls.mapM number))
  | ["need", p] => do
    let (x, q) ← spot p
    return some (.need x q)
  | ["void", p] => do
    let (x, q) ← spot p
    return some (.void x q)
  | ["fill", p] => do
    let (x, q) ← spot p
    return some (.fill x q)
  | _ => return none

def lastBlock (f : Body) (g : Block → Block) : Body :=
  { f with blocks := f.blocks.modify (f.blocks.size - 1) g }

def lastClaim (f : Body) (g : Claim → Claim) : Body :=
  { f with claims := f.claims.modify (f.claims.size - 1) g }

/-- Add one line to the function. Its operations are collected backwards. -/
def line (f : Body) (words : List String) : Except String Body := do
  match words with
  | ["locals", n] => return { f with locals := ← number n }
  | ["lent"] => return { f with loans := f.loans.push ⟨⟨f.locals, [], none⟩, false, true⟩ }
  | ["loan", w, p] => return { f with loans := f.loans.push ⟨← place p, ← write w, false⟩ }
  | "block" :: next =>
    return { f with
      blocks := f.blocks.push ⟨[], ← next.mapM number⟩
      claims := f.claims.push ⟨Array.replicate f.locals 0, 0, []⟩ }
  | "live" :: xs =>
    let live ← bits xs
    return lastClaim f fun c => { c with live }
  | "row" :: x :: ls =>
    let x ← number x
    let row ← bits ls
    return lastClaim f fun c => { c with rows := c.rows.setIfInBounds x row }
  | ["empty", p] =>
    let p ← spot p
    return lastClaim f fun c => { c with void := p :: c.void }
  | _ =>
    match ← operation words with
    | some o => return lastBlock f fun b => { b with ops := o :: b.ops }
    | none => .error s!"nobody knows `{" ".intercalate words}`"

def Body.check (f : Body) : Bool :=
  Melo.check (f.blocks.map fun b => { b with ops := b.ops.reverse }) f.loans f.claims

/-- Say what the checker does not accept, for people. -/
partial def Body.why (f : Body) : String := Id.run do
  for i in List.range f.blocks.size do
    let some b := f.blocks[i]? | continue
    let some c := f.claims[i]? | continue
    let rec go (ops : List Op) (k : Known) : Except String Nat :=
      match ops with
      | [] => match walk f.loans f.claims b.next [] k with
        | some live => .ok live
        | none => .error "what is claimed for the next block"
      | o :: ops => do
        let live ← go ops (o.after f.loans k)
        if o.fine f.loans k live then .ok (o.before live) else .error s!"{repr o}"
    match go b.ops.reverse ⟨c.rows, 0, c.void⟩ with
    | .error e => return s!"block {i}: {e}"
    | .ok live => if !within live c.live then return s!"block {i}: who is read later"
  return "the blocks"

structure Count where
  right : Nat := 0
  skipped : Nat := 0
  wrong : Nat := 0

def audit (path : String) (count : Count) : IO Count := do
  let mut count := count
  let mut f : Option Body := none
  let mut n := 0
  for text in ← IO.FS.lines path do
    n := n + 1
    let words := (text.splitOn " ").filter (· != "")
    match f, words with
    | none, "skip" :: _ => count := { count with skipped := count.skipped + 1 }
    | none, "fn" :: name => f := some { name := " ".intercalate name }
    | some g, ["end"] =>
      if g.check then count := { count with right := count.right + 1 }
      else
        IO.eprintln s!"{path}: `{g.name}` is not shown to be right: {g.why}"
        count := { count with wrong := count.wrong + 1 }
      f := none
    | some g, _ =>
      match line g words with
      | .ok g => f := some g
      | .error e => throw <| IO.userError s!"{path}:{n}: {e}"
    | none, _ => throw <| IO.userError s!"{path}:{n}: a function is missing"
  if f.isSome then throw <| IO.userError s!"{path}: the last function has no end"
  return count

def main (paths : List String) : IO UInt32 := do
  if paths.isEmpty then
    IO.eprintln "Usage: audit FILE..."
    return 2
  let mut count : Count := {}
  for path in paths do
    count ← audit path count
  IO.println s!"{count.right} right, {count.wrong} wrong, {count.skipped} not in the model"
  return if count.wrong == 0 then 0 else 1
