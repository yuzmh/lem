/- Sound.lean - What stays true while a function runs.

   Part of the Melo project, under the MIT License.
   SPDX-License-Identifier: MIT -/

import Melo.Tree
import Melo.Bits

/-! The checker is right: what it accepts never uses a broken reference, nor a value that is not
there. The proof keeps `Inv`, which ties the claims to the state, over each operation. -/

namespace Melo

variable {t : Array Loan} {s : State} {R : Array Nat} {L P : Nat}

/-- The loan of `j` has to be known: `j` borrows a local, or a `&mut` that somebody still has. -/
def Counts (s : State) (j : Nat) : Prop :=
  (s.ref j).chain = [j] ∨ ∃ o z q, o < j ∧ (s.ref j).chain = j :: (s.ref o).chain ∧
    (s.ref o).excl = true ∧ s.held z q o

/-- What is so in each state, whatever the checker knows. -/
structure Base (t : Array Loan) (s : State) : Prop where
  tree : Tree s
  old : ∀ x p i, s.held x p i → i < s.next
  bound : ∀ i, s.broken i → i < s.next
  far : ∀ i n, i < s.next → (s.ref i).reg = .out n → n < s.next
  root : ∀ k x, k < s.next → (s.ref k).chain = [k] → (s.ref k).reg = .loc x →
    ∃ l n, (s.ref k).lab = some l ∧ t[l]? = some n ∧ n.place = ⟨x, (s.ref k).path, none⟩ ∧
      n.excl = (s.ref k).excl
  others : ∀ k m l, k < s.next → (s.ref k).chain = [k] → (s.ref k).reg = .out m →
    (s.ref k).lab = some l → ∃ n, t[l]? = some n ∧ n.outer = true ∧ n.place.deref = none
  /-- Only one place has a `&mut`. -/
  once : ∀ i x p y q, (s.ref i).excl = true → s.held x p i → s.held y q i → x = y ∧ p = q
  /-- Two references to the same memory are both shared, or one was made through the other. -/
  apart : ∀ i j, i < s.next → j < s.next → ¬ s.broken i → ¬ s.broken j →
    (s.ref i).reg = (s.ref j).reg → meets (s.ref i).path (s.ref j).path = true →
    i ∉ (s.ref j).chain → j ∉ (s.ref i).chain → (s.ref i).excl = false ∧ (s.ref j).excl = false
  /-- What was made through a `&mut` names the place where that still is. -/
  kids : ∀ c o x p, c < s.next → o < c → (s.ref c).chain = c :: (s.ref o).chain →
    (s.ref o).excl = true → ¬ s.broken c → s.held x p o →
    ∃ l n q, (s.ref c).lab = some l ∧ t[l]? = some n ∧ n.place = ⟨x, p, some (true, q)⟩ ∧
      (s.ref c).path = (s.ref o).path ++ q ∧ ((s.ref c).excl = true → n.excl = true)

/-- All that the locals in `L` have is whole, and its loans are in `R`. -/
structure Lives (R : Array Nat) (L : Nat) (s : State) : Prop where
  good : ∀ x p i j, L.testBit x = true → s.held x p i → j ∈ (s.ref i).chain → ¬ s.broken j
  labs : ∀ x p i j l, L.testBit x = true → s.held x p i → j ∈ (s.ref i).chain →
    (s.ref j).lab = some l → Counts s j → (row R x).testBit l = true

/-- The same for what a call got, which nobody else can use any more if it is `&mut`. -/
structure Pool (P : Nat) (s : State) : Prop where
  old : ∀ o, s.pool o → o < s.start ∧ s.start ≤ s.next
  good : ∀ o j, s.pool o → j ∈ (s.ref o).chain → ¬ s.broken j
  labs : ∀ o j l, s.pool o → j ∈ (s.ref o).chain → (s.ref j).lab = some l → Counts s j →
    P.testBit l = true
  gone : ∀ o x p, s.pool o → (s.ref o).excl = true → ¬ s.held x p o
  apart : ∀ o k, s.pool o → k < s.start → ¬ s.broken k → (s.ref k).reg = (s.ref o).reg →
    meets (s.ref o).path (s.ref k).path = true → k ∉ (s.ref o).chain →
    (s.ref k).excl = false ∧ (s.ref o).excl = false

structure Inv (t : Array Loan) (R : Array Nat) (P L : Nat) (s : State) : Prop where
  base : Base t s
  lives : Lives R L s
  pool : Pool P s

/-- If somebody has `i`, and `i` was made through the `&mut` `o`, then the loan of what came after
`o` is known. -/
theorem known (B : Base t s) (V : Lives R L s) {x p i j o y q}
    (hx : L.testBit x = true) (hi : s.held x p i) (hj : j ∈ (s.ref i).chain)
    (ho : o ∈ (s.ref j).chain) (ne : o ≠ j) (ex : (s.ref o).excl = true) (hq : s.held y q o) :
    ∃ l n a r, (row R x).testBit l = true ∧ t[l]? = some n ∧
      n.place = ⟨y, q, some (true, a)⟩ ∧ (s.ref j).path = (s.ref o).path ++ (a ++ r) ∧
      ((s.ref j).excl = true → n.excl = true) := by
  have hi' := B.old _ _ _ hi
  have uj := B.tree.up hi' hj
  have hj' : j < s.next := by omega
  obtain ⟨c, hc, lt, ec⟩ := B.tree.child hj' ho ne
  have uc := B.tree.up hj' hc
  have ic := uj.2.2.2.2 c hc
  obtain ⟨l, n, a, h1, h2, h3, h4, h5⟩ :=
    B.kids c o y q (by omega) lt ec ex (V.good x p i c hx hi ic) hq
  obtain ⟨r, hr⟩ := uc.2.2.1
  exact ⟨l, n, a, r, V.labs x p i c l hx hi ic h1 (.inr ⟨o, y, q, lt, ec, ex, hq⟩), h2, h3,
    by rw [hr, h4, List.append_assoc], fun e => h5 (uc.2.2.2.1 e)⟩

/-- An access that the checker allows breaks nothing that is needed. -/
theorem calm (B : Base t s) (V : Lives R L s) {w pl r a c x p i j}
    (hx : L.testBit x = true) (hi : s.held x p i) (hj : j ∈ (s.ref i).chain)
    (at_ : At s pl r a c) (lg : Op.fine.legal w pl = true)
    (ok : ∀ o, pl.deref.isSome = true → s.held pl.base pl.path o → ¬ s.broken o)
    (no : ∀ l n, (row R x).testBit l = true → t[l]? = some n → touches w pl n = false)
    (hit : Hits s w r a c j) : False := by
  obtain ⟨lt, er, ov, ex, nc⟩ := hit
  have hi' := B.old _ _ _ hi
  have uj := B.tree.up hi' hj
  have gj := V.good x p i j hx hi hj
  unfold At at at_
  cases hd : pl.deref with
  | none =>
    simp only [hd] at at_
    obtain ⟨rfl, rfl, rfl⟩ := at_
    obtain ⟨k, hk, ek⟩ := B.tree.top lt
    have uk := B.tree.up lt hk
    obtain ⟨l, n, h1, h2, h3, h4⟩ := B.root k pl.base (by omega) ek (by rw [uk.2.1, er])
    have hl := V.labs x p i k l hx hi (uj.2.2.2.2 k hk) h1 (.inl ek)
    obtain ⟨q, hq⟩ := uk.2.2.1
    rw [hq] at ov
    have := no l n hl h2
    have ex' : (w || n.excl) = true := by
      rw [h4]
      rcases ex with e | e
      · simp [e]
      · simp [uk.2.2.2.1 e]
    simp [touches, h3, hd, ex', meets_whole ov] at this
  | some d =>
    obtain ⟨m, q⟩ := d
    simp only [hd] at at_
    obtain ⟨o, ho, em, rfl, rfl, rfl⟩ := at_
    have lo := B.old _ _ _ ho
    have go := ok o (by simp [hd]) ho
    have eo : w = true → (s.ref o).excl = true := fun e => by
      subst e
      simpa [Op.fine.legal, hd, em] using lg
    by_cases oj : o ∈ (s.ref j).chain
    · have ne : o ≠ j := fun e => nc (e ▸ B.tree.self lo)
      have exo : (s.ref o).excl = true := by
        rcases ex with e | e
        · exact eo e
        · exact (B.tree.up lt oj).2.2.2.1 e
      obtain ⟨l, n, b, r, h1, h2, h3, h4, h5⟩ := known B V hx hi hj oj ne exo ho
      rw [h4] at ov
      have := no l n h1 h2
      have ex' : (w || n.excl) = true := by
        rcases ex with e | e
        · simp [e]
        · simp [h5 e]
      simp [touches, h3, hd, ex', meets_whole (meets_below ov)] at this
    · have := B.apart o j lo lt go gj er.symm
        (by rw [meets_symm] at ov ⊢; exact meets_whole ov) oj nc
      rcases ex with e | e
      · simp [eo e] at this
      · simp [e] at this

/-- The same for moving `&mut`. -/
theorem calmTaken (B : Base t s) (V : Lives R L s) {S : Path → Nat → Prop} {y q x p i j}
    (hx : L.testBit x = true) (hy : L.testBit y = true)
    (hi : s.held x p i) (hj : j ∈ (s.ref i).chain)
    (hS : ∀ a o, S a o → s.held y a o ∧ meets q a = true)
    (no : ∀ l n, (row R x).testBit l = true → t[l]? = some n → through y q n = false)
    (hit : Taken s S j) : False := by
  obtain ⟨a, o, so, exo, lt, er, ov, _, nc⟩ := hit
  obtain ⟨ho, mq⟩ := hS a o so
  have lo := B.old _ _ _ ho
  have go := V.good y a o o hy ho (B.tree.self lo)
  have gj := V.good x p i j hx hi hj
  by_cases oj : o ∈ (s.ref j).chain
  · have ne : o ≠ j := fun e => nc (e ▸ B.tree.self lo)
    obtain ⟨l, n, b, r, h1, h2, h3, _⟩ := known B V hx hi hj oj ne exo ho
    have := no l n h1 h2
    simp [through, h3, mq] at this
  · have := B.apart o j lo lt go gj er.symm ov oj nc
    simp [exo] at this

/-- Breaking what is not needed. -/
theorem Base.break (B : Base t s) (K : Nat → Prop) (hK : ∀ i, K i → i < s.next) :
    Base t (s.break K) where
  tree := B.tree
  old := B.old
  bound i h := h.elim (B.bound i) (hK i)
  far := B.far
  root := B.root
  others := B.others
  once := B.once
  apart i j hi hj bi bj := B.apart i j hi hj (fun h => bi (.inl h)) (fun h => bj (.inl h))
  kids c o x p hc lt e ex b := B.kids c o x p hc lt e ex (fun h => b (.inl h))

theorem Lives.break (V : Lives R L s) {K : Nat → Prop}
    (h : ∀ x p i j, L.testBit x = true → s.held x p i → j ∈ (s.ref i).chain → ¬ K j) :
    Lives R L (s.break K) where
  good x p i j hx hi hj b := b.elim (V.good x p i j hx hi hj) (h x p i j hx hi hj)
  labs := V.labs

theorem Lives.less (V : Lives R L s) {M : Nat} (h : ∀ x, M.testBit x = true → L.testBit x = true) :
    Lives R M s where
  good x p i j hx := V.good x p i j (h x hx)
  labs x p i j l hx := V.labs x p i j l (h x hx)

theorem Pool.none (h : ∀ i, ¬ s.pool i) : Pool P s where
  old o x := absurd x (h o)
  good o _ x := absurd x (h o)
  labs o _ _ x := absurd x (h o)
  gone o _ _ x := absurd x (h o)
  apart o _ x := absurd x (h o)

theorem Base.free (B : Base t s) : Base t s.free := ⟨B.tree, B.old, B.bound, B.far, B.root, B.others, B.once, B.apart, B.kids⟩

theorem Lives.free (V : Lives R L s) : Lives R L s.free := ⟨V.good, V.labs⟩

/-- References go to other places: `H` is who has them then. -/
theorem Base.shift (B : Base t s) (H : Nat → Path → Nat → Prop) {pool start void}
    (from_ : ∀ x p i, H x p i → ∃ y q, s.held y q i)
    (once : ∀ i x p y q, (s.ref i).excl = true → H x p i → H y q i → x = y ∧ p = q)
    (stay : ∀ c o x p, c < s.next → o < c → (s.ref c).chain = c :: (s.ref o).chain →
      (s.ref o).excl = true → ¬ s.broken c → H x p o → s.held x p o) :
    Base t { s with held := H, pool := pool, start := start, void := void } where
  tree := B.tree
  old x p i h := (from_ x p i h).elim fun y ⟨q, h⟩ => B.old y q i h
  bound := B.bound
  far := B.far
  root := B.root
  others := B.others
  once := once
  apart := B.apart
  kids c o x p hc lt e ex b h := B.kids c o x p hc lt e ex b (stay c o x p hc lt e ex b h)

theorem Lives.shift (V : Lives R L s) (H : Nat → Path → Nat → Prop) {R' : Array Nat} {L' : Nat}
    {pool start void}
    (from_ : ∀ x p i, H x p i → ∃ y q, s.held y q i)
    (src : ∀ x p i, L'.testBit x = true → H x p i → ∃ y q, L.testBit y = true ∧ s.held y q i ∧
      ∀ j l, j ∈ (s.ref i).chain → (s.ref j).lab = some l → (row R y).testBit l = true →
        Counts { s with held := H } j → (row R' x).testBit l = true) :
    Lives R' L' { s with held := H, pool := pool, start := start, void := void } where
  good x p i j hx hi hj := by
    obtain ⟨y, q, hy, h, _⟩ := src x p i hx hi
    exact V.good y q i j hy h hj
  labs x p i j l hx hi hj hl hc := by
    obtain ⟨y, q, hy, h, k⟩ := src x p i hx hi
    refine k j l hj hl (V.labs y q i j l hy h hj hl ?_) hc
    rcases hc with e | ⟨o, z, a, lt, e, ex, ho⟩
    · exact .inl e
    · obtain ⟨z', a', ho'⟩ := from_ z a o ho
      exact .inr ⟨o, z', a', lt, e, ex, ho'⟩

theorem set_other {α : Type} (f : Nat → α) {i k : Nat} (v : α) (h : k ≠ i) : set f i v k = f k := by
  simp [set, h]

theorem set_self {α : Type} (f : Nat → α) (i : Nat) (v : α) : set f i v i = v := by simp [set]

section add

variable {r : Ref} {d : Nat} {p : Path}

theorem ref_old {i : Nat} (h : i < s.next) : (s.add r d p).ref i = s.ref i :=
  set_other _ _ (by omega)

theorem ref_new : (s.add r d p).ref s.next = r := set_self _ _ _

/-- A new reference, which was made through none or through an older one. -/
theorem Base.add (B : Base t s)
    (hc : r.chain = [s.next] ∨ ∃ o q, o < s.next ∧ r.chain = s.next :: (s.ref o).chain ∧
      r.reg = (s.ref o).reg ∧ r.path = (s.ref o).path ++ q ∧
      (r.excl = true → (s.ref o).excl = true))
    (hf : ∀ n, r.reg = .out n → n ≤ s.next)
    (hr : ∀ x, r.chain = [s.next] → r.reg = .loc x →
      ∃ l n, r.lab = some l ∧ t[l]? = some n ∧ n.place = ⟨x, r.path, none⟩ ∧ n.excl = r.excl)
    (ho : ∀ m l, r.chain = [s.next] → r.reg = .out m → r.lab = some l →
      ∃ n, t[l]? = some n ∧ n.outer = true ∧ n.place.deref = none)
    (ha : ∀ j, j < s.next → ¬ s.broken j → (s.ref j).reg = r.reg →
      meets r.path (s.ref j).path = true → j ∉ r.chain → r.excl = false ∧ (s.ref j).excl = false)
    (hk : ∀ o x q, o < s.next → r.chain = s.next :: (s.ref o).chain → (s.ref o).excl = true →
      s.held x q o → ∃ l n a, r.lab = some l ∧ t[l]? = some n ∧ n.place = ⟨x, q, some (true, a)⟩ ∧
        r.path = (s.ref o).path ++ a ∧ (r.excl = true → n.excl = true)) :
    Base t (s.add r d p) := by
  have split : ∀ {i}, i < (s.add r d p).next → i < s.next ∨ i = s.next := fun h => by
    have : _ < s.next + 1 := h
    omega
  have fresh : ∀ x q, ¬ s.held x q s.next := fun x q h => absurd (B.old _ _ _ h) (by omega)
  constructor
  · intro i hi
    rcases split hi with h | rfl
    · rw [ref_old h]
      rcases B.tree i h with e | ⟨o, q, lt, e⟩
      · exact .inl e
      · exact .inr ⟨o, q, lt, by rw [ref_old (by omega)]; exact e⟩
    · rw [ref_new]
      rcases hc with e | ⟨o, q, lt, e⟩
      · exact .inl e
      · exact .inr ⟨o, q, lt, by rw [ref_old lt]; exact e⟩
  · rintro x q i (h | ⟨_, _, rfl⟩)
    · exact Nat.lt_succ_of_lt (B.old _ _ _ h)
    · exact Nat.lt_succ_self _
  · exact fun i h => Nat.lt_succ_of_lt (B.bound i h)
  · intro i n hi e
    rcases split hi with h | rfl
    · rw [ref_old h] at e
      exact Nat.lt_succ_of_lt (B.far i n h e)
    · rw [ref_new] at e
      exact Nat.lt_succ_of_le (hf n e)
  · intro k x hk'
    rcases split hk' with h | rfl
    · rw [ref_old h]
      exact B.root k x h
    · rw [ref_new]
      exact hr x
  · intro k m l hk'
    rcases split hk' with h | rfl
    · rw [ref_old h]
      exact B.others k m l h
    · rw [ref_new]
      exact ho m l
  · rintro i x a y b ex (h | ⟨rfl, rfl, rfl⟩) (h' | ⟨rfl, rfl, e⟩)
    · rw [ref_old (B.old _ _ _ h)] at ex
      exact B.once i x a y b ex h h'
    · exact absurd (e ▸ h) (fresh _ _)
    · exact absurd h' (fresh _ _)
    · exact ⟨rfl, rfl⟩
  · intro i j hi hj bi bj
    rcases split hi with h | rfl <;> rcases split hj with h' | rfl
    · rw [ref_old h, ref_old h']
      exact B.apart i j h h' bi bj
    · rw [ref_old h, ref_new]
      intro e m n _
      exact (ha i h bi e (by rw [meets_symm]; exact m) n).symm
    · rw [ref_old h', ref_new]
      intro e m _ n
      exact ha j h' bj e.symm m n
    · rw [ref_new]
      intro _ _ n
      rcases hc with e | ⟨o, q, _, e, _⟩ <;> simp [e] at n
  · intro c o x q hc' lt e ex b h
    have ho : o < s.next := by
      have : c < s.next + 1 := hc'
      omega
    have h' : s.held x q o := h.elim id fun h => absurd h.2.2 (by omega)
    rw [ref_old ho] at e ex
    rcases split hc' with l | rfl
    · rw [ref_old l] at e
      rw [ref_old l, ref_old ho]
      exact B.kids c o x q l lt e ex b h'
    · rw [ref_new] at e
      rw [ref_new, ref_old ho]
      exact hk o x q ho e ex h'

theorem counts_old {j : Nat} (h : j < s.next) (c : Counts (s.add r d p) j) : Counts s j := by
  unfold Counts at c
  rw [ref_old h] at c
  rcases c with e | ⟨o, z, q, lt, e, ex, ho⟩
  · exact .inl e
  · rw [ref_old (by omega)] at e ex
    exact .inr ⟨o, z, q, lt, e, ex, ho.elim id fun h => absurd h.2.2 (by omega)⟩

theorem Lives.add (B : Base t s) (V : Lives R L s) {R' : Array Nat}
    (hR : ∀ x l, L.testBit x = true → (row R x).testBit l = true → (row R' x).testBit l = true)
    (hn : L.testBit d = true → ∀ j, j ∈ r.chain → j = s.next ∨ (j < s.next ∧ ¬ s.broken j ∧
      ∀ l, (s.ref j).lab = some l → Counts s j → (row R' d).testBit l = true))
    (hl : ∀ l, r.lab = some l → (row R' d).testBit l = true) :
    Lives R' L (s.add r d p) := by
  constructor
  · rintro x q i j hx (h | ⟨rfl, rfl, rfl⟩) hj
    · rw [ref_old (B.old _ _ _ h)] at hj
      exact V.good x q i j hx h hj
    · rw [ref_new] at hj
      rcases hn hx j hj with rfl | h
      · exact fun b => absurd (B.bound _ b) (by omega)
      · exact h.2.1
  · rintro x q i j l hx (h | ⟨rfl, rfl, rfl⟩) hj lab c
    · rw [ref_old (B.old _ _ _ h)] at hj
      have lt : j < s.next := Nat.lt_of_le_of_lt (B.tree.up (B.old _ _ _ h) hj).1 (B.old _ _ _ h)
      rw [ref_old lt] at lab
      exact hR x l hx (V.labs x q i j l hx h hj lab (counts_old lt c))
    · rw [ref_new] at hj
      rcases hn hx j hj with rfl | ⟨lt, _, h⟩
      · rw [ref_new] at lab
        exact hl l lab
      · rw [ref_old lt] at lab
        exact h l lab (counts_old lt c)

end add

end Melo
