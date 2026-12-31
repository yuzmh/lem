/- Keep.lean - Each operation keeps that.

   Part of the Melo project, under the MIT License.
   SPDX-License-Identifier: MIT -/

import Melo.Sound

/-! Each operation that the checker allows keeps the invariant. -/

namespace Melo

variable {t : Array Loan} {s s' : State} {k : Known} {live : Nat}

set_option linter.unusedVariables false

theorem bit_with (a x y : Nat) :
    (a ||| 1 <<< y).testBit x = true ↔ a.testBit x = true ∨ y = x := by
  rw [Nat.testBit_or, bit_one]
  simp

theorem hits_bound {w r a c j} (h : Hits s w r a c j) : j < s.next := h.1

theorem taken_bound {S j} (h : Taken s S j) : j < s.next := h.elim fun _ ⟨_, _, _, h⟩ => h.1

theorem fine_place {w p} (h : free t k.rows live (touches w p) = true) :
    ∀ x l n, live.testBit x = true → (row k.rows x).testBit l = true → t[l]? = some n →
      touches w p n = false := fun _ _ _ a b c => free_bit h a b c

/-- What an access to a place needs, and what it leaves. -/
theorem access {w p r a c} {live₀ : Nat} (B : Base t s) (V : Lives k.rows live₀ s)
    (up : ∀ x, live.testBit x = true → live₀.testBit x = true)
    (hb : p.deref.isSome = true → live₀.testBit p.base = true)
    (hf : free t k.rows live (touches w p) = true) (hg : Op.fine.legal w p = true)
    (ha : At s p r a c) :
    Base t (s.break (Hits s w r a c)) ∧ Lives k.rows live (s.break (Hits s w r a c)) :=
  ⟨B.break _ fun _ h => h.1, (V.less up).break fun x q i j hx hi hj hit =>
    calm B V (up x hx) hi hj ha hg
      (fun o hd ho => V.good _ _ _ _ (hb hd) ho (B.tree.self (B.old _ _ _ ho)))
      (fun l n h1 h2 => fine_place hf x l n hx h1 h2) hit⟩

theorem base_up (p : Place) (live x : Nat) (h : live.testBit x = true) :
    (if p.deref.isSome then live ||| 1 <<< p.base else live).testBit x = true := by
  split
  · exact (bit_with _ _ _).2 (.inl h)
  · exact h

theorem base_read (p : Place) (live : Nat) (h : p.deref.isSome = true) :
    (if p.deref.isSome then live ||| 1 <<< p.base else live).testBit p.base = true := by
  rw [ite_eq_left h]
  exact (bit_with _ _ _).2 (.inr rfl)

theorem keep_look {w p} (B : Base t s) (V : Lives k.rows ((Op.look w p).before live) s)
    (f : (Op.look w p).fine t k live = true) (a : Act (.look w p) s s') :
    Base t s' ∧ Lives k.rows live s' ∧ ∀ i, ¬ s'.pool i := by
  simp only [Op.fine, Bool.and_eq_true] at f
  cases a with
  | look h =>
    obtain ⟨x, y⟩ := access B V (base_up p live) (base_read p live) f.1 f.2 h
    exact ⟨x, y, fun _ => id⟩

theorem keep_copy {x p d} (B : Base t s) (V : Lives k.rows ((Op.copy x p d).before live) s)
    (f : (Op.copy x p d).fine t k live = true) (a : Act (.copy x p d) s s') :
    Base t s' ∧ Lives (join k.rows d (row k.rows x)) live s' ∧ ∀ i, ¬ s'.pool i := by
  simp only [Op.fine, decide_eq_true_eq] at f
  cases a with
  | copy S g hS =>
    refine ⟨B.shift _ ?_ ?_ ?_, V.shift _ ?_ ?_, fun _ => id⟩
    · rintro y q i (h | ⟨_, o, h, _⟩)
      · exact ⟨y, q, h⟩
      · exact ⟨x, o, (hS o i h).1⟩
    · rintro i y a z b ex (h | ⟨_, o, h, _⟩) (h' | ⟨_, o', h', _⟩)
      · exact B.once i y a z b ex h h'
      · simp [(hS o' i h').2] at ex
      · simp [(hS o i h).2] at ex
      · simp [(hS o i h).2] at ex
    · rintro c o y q _ _ _ ex _ (h | ⟨_, u, h, _⟩)
      · exact h
      · simp [(hS u o h).2] at ex
    · rintro y q i (h | ⟨_, o, h, _⟩)
      · exact ⟨y, q, h⟩
      · exact ⟨x, o, (hS o i h).1⟩
    · rintro y q i hy (h | ⟨rfl, o, h, _⟩)
      · refine ⟨y, q, (bit_with _ _ _).2 (.inl hy), h, fun j l _ _ m _ => ?_⟩
        rw [row_join _ _ f]
        split
        · rename_i e
          subst e
          simp [m]
        · exact m
      · refine ⟨x, o, (bit_with _ _ _).2 (.inr rfl), (hS o i h).1, fun j l _ _ m _ => ?_⟩
        rw [row_join _ _ f]
        simp [m]

theorem keep_move {x p d} (B : Base t s) (V : Lives k.rows ((Op.move x p d).before live) s)
    (f : (Op.move x p d).fine t k live = true) (a : Act (.move x p d) s s') :
    Base t s' ∧ Lives (join k.rows d (row k.rows x)) live s' ∧ ∀ i, ¬ s'.pool i := by
  simp only [Op.fine, Bool.and_eq_true, decide_eq_true_eq] at f
  have hx : ((Op.move x p d).before live).testBit x = true := (bit_with _ _ _).2 (.inr rfl)
  cases a with
  | move S g hS =>
    have B' := B.break (Taken s S) fun _ => taken_bound
    have V' : Lives k.rows ((Op.move x p d).before live) (s.break (Taken s S)) :=
      V.break fun y q i j hy hi hj => calmTaken B V hy hx hi hj hS
        fun l n h1 h2 => free_bit f.1.1 hy h1 h2
    refine ⟨B'.shift _ ?_ ?_ ?_, V'.shift _ ?_ ?_, fun _ => id⟩
    · rintro y q i (h | ⟨_, o, h, _⟩)
      · exact ⟨y, q, h.1⟩
      · exact ⟨x, o, (hS o i h).1⟩
    · rintro i y a z b ex (h | ⟨rfl, o, h, rfl⟩) (h' | ⟨rfl, o', h', rfl⟩)
      · exact B.once i y a z b ex h.1 h'.1
      · obtain ⟨rfl, rfl⟩ := B.once i _ _ _ _ ex h.1 (hS o' i h').1
        exact absurd ⟨rfl, h'⟩ h.2
      · obtain ⟨rfl, rfl⟩ := B.once i _ _ _ _ ex h'.1 (hS o i h).1
        exact absurd ⟨rfl, h⟩ h'.2
      · obtain ⟨_, rfl⟩ := B.once i _ _ _ _ ex (hS o i h).1 (hS o' i h').1
        exact ⟨rfl, rfl⟩
    · rintro c o y q hc lt e ex b (h | ⟨_, u, h, _⟩)
      · exact h.1
      · have hc : c < s.next := hc
        have e : (s.ref c).chain = c :: (s.ref o).chain := e
        have lo : o < s.next := by omega
        have up := B.tree.up hc (e ▸ List.mem_cons_of_mem _ (B.tree.self lo))
        obtain ⟨r, hr⟩ := up.2.2.1
        exact absurd (.inr ⟨u, o, h, ex, hc, up.2.1.symm, by rw [hr]; exact meets_start _ _,
          .inl rfl, B.tree.notin lo lt⟩) b
    · rintro y q i (h | ⟨_, o, h, _⟩)
      · exact ⟨y, q, h.1⟩
      · exact ⟨x, o, (hS o i h).1⟩
    · rintro y q i hy (h | ⟨rfl, o, h, _⟩)
      · refine ⟨y, q, (bit_with _ _ _).2 (.inl hy), h.1, fun j l _ _ m _ => ?_⟩
        rw [row_join _ _ f.1.2]
        split
        · rename_i e
          subst e
          simp [m]
        · exact m
      · refine ⟨x, o, hx, (hS o i h).1, fun j l _ _ m _ => ?_⟩
        rw [row_join _ _ f.1.2]
        simp [m]

theorem keep_borrow {w p l d} (B : Base t s)
    (V : Lives k.rows ((Op.borrow w p l d).before live) s)
    (f : (Op.borrow w p l d).fine t k live = true) (a : Act (.borrow w p l d) s s') :
    Base t s' ∧ Lives ((Op.borrow w p l d).after t k).rows live s' ∧ ∀ i, ¬ s'.pool i := by
  simp only [Op.fine, Bool.and_eq_true, decide_eq_true_eq, beq_iff_eq] at f
  obtain ⟨⟨⟨f1, f2⟩, f3⟩, f4⟩ := f
  cases a with
  | @borrow _ _ _ _ _ r a c q h =>
    obtain ⟨B', V'⟩ := access B V (base_up p live) (base_read p live) f1 f2 h
    have key : (c = [] ∧ p.deref = none ∧ r = .loc p.base ∧ a = p.path) ∨
        ∃ o m b, p.deref = some (m, b) ∧ s.held p.base p.path o ∧ (s.ref o).excl = m ∧
          c = (s.ref o).chain ∧ r = (s.ref o).reg ∧ a = (s.ref o).path ++ b := by
      unfold At at h
      cases hd : p.deref with
      | none =>
        simp only [hd] at h
        exact .inl ⟨h.2.2, rfl, h.1, h.2.1⟩
      | some e =>
        obtain ⟨m, b⟩ := e
        simp only [hd] at h
        obtain ⟨o, h1, h2, h3, h4, h5⟩ := h
        exact .inr ⟨o, m, b, rfl, h1, h2, h5, h3, h4⟩
    refine ⟨B'.add ?_ ?_ ?_ ?_ ?_ ?_, Lives.add B' V' ?_ ?_ ?_, fun _ => id⟩
    · rcases key with ⟨rfl, _⟩ | ⟨o, m, b, hd, ho, em, rfl, rfl, rfl⟩
      · exact .inl rfl
      · refine .inr ⟨o, b, B.old _ _ _ ho, rfl, rfl, rfl, fun e => ?_⟩
        have e : w = true := e
        subst e
        show (s.ref o).excl = true
        simpa [Op.fine.legal, hd, em] using f2
    · intro n e
      rcases key with ⟨_, _, rfl, _⟩ | ⟨o, m, b, _, ho, _, _, rfl, _⟩
      · cases e
      · exact Nat.le_of_lt (B.far o n (B.old _ _ _ ho) e)
    · intro x e er
      rcases key with ⟨rfl, hd, rfl, rfl⟩ | ⟨o, m, b, hd, ho, em, rfl, rfl, rfl⟩
      · refine ⟨l, ⟨p, w, false⟩, rfl, f3, ?_, rfl⟩
        obtain ⟨pb, pp, pd⟩ := p
        simp only [Region.loc.injEq] at er
        simp only at hd
        simp [er, hd]
      · have := B.tree.self (B.old _ _ _ ho)
        have e : s.next :: (s.ref o).chain = [s.next] := e
        simp at e
        simp [e] at this
    · intro m l' e er _
      rcases key with ⟨rfl, hd, rfl, rfl⟩ | ⟨o, m, b, hd, ho, em, rfl, rfl, rfl⟩
      · cases er
      · have := B.tree.self (B.old _ _ _ ho)
        have e : s.next :: (s.ref o).chain = [s.next] := e
        simp at e
        simp [e] at this
    · intro j hj bj er m n
      refine Classical.byContradiction fun no => bj (.inr ⟨hj, er, m, ?_, ?_⟩)
      · cases w
        · right
          cases e : (s.ref j).excl
          · exact absurd ⟨rfl, e⟩ no
          · rfl
        · exact .inl rfl
      · exact fun h => n (List.mem_cons_of_mem _ h)
    · intro o' x q' lt e ex ho'
      rcases key with ⟨rfl, _⟩ | ⟨o, m, b, hd, ho, em, rfl, rfl, rfl⟩
      · have := B.tree.self lt
        have e : [s.next] = s.next :: (s.ref o').chain := e
        simp at e
        simp [e] at this
      · have e : (s.ref o).chain = (s.ref o').chain := (List.cons.inj e).2
        have lo := B.old _ _ _ ho
        have x1 := (B.tree.up lt (e ▸ B.tree.self lo)).1
        have x2 := (B.tree.up lo (e ▸ B.tree.self lt)).1
        obtain rfl : o = o' := by omega
        have ex : (s.ref o).excl = true := ex
        obtain ⟨rfl, rfl⟩ := B.once o _ _ _ _ ex ho ho'
        refine ⟨l, ⟨p, w, false⟩, b, rfl, f3, ?_, rfl, id⟩
        obtain ⟨pb, pp, pd⟩ := p
        simp only at hd
        simp [hd, ← em, ex]
    · intro x l' _ m
      simp only [Op.after]
      rw [row_join _ _ f4]
      split
      · rename_i e
        subst e
        simp [m]
      · exact m
    · intro hd j hj
      rcases key with ⟨rfl, _⟩ | ⟨o, m, b, hd', ho, em, rfl, rfl, rfl⟩
      · exact .inl (List.mem_singleton.1 hj)
      · rcases List.mem_cons.1 hj with rfl | hj
        · exact .inl rfl
        · have lo := B.old _ _ _ ho
          have hb := base_read p live (by simp [hd'])
          refine .inr ⟨Nat.lt_of_le_of_lt (B.tree.up lo hj).1 lo, ?_, fun l' h1 h2 => ?_⟩
          · exact fun x => x.elim (V.good _ _ _ _ hb ho hj) fun x => x.2.2.2.2 hj
          · have := V.labs _ _ _ _ l' hb ho hj h1 h2
            simp only [Op.after]
            rw [row_join _ _ f4]
            simp [hd', this]
    · intro l' e
      have e : some l = some l' := e
      cases e
      simp only [Op.after]
      rw [row_join _ _ f4]
      simp

theorem keep_clear {x} (B : Base t s) (V : Lives k.rows ((Op.clear x).before live) s)
    (a : Act (.clear x) s s') :
    Base t s' ∧ Lives ((Op.clear x).after t k).rows live s' ∧ ∀ i, ¬ s'.pool i := by
  cases a with
  | clear =>
    refine ⟨B.shift _ ?_ ?_ ?_, V.shift _ ?_ ?_, fun _ => id⟩
    · exact fun y q i h => ⟨y, q, h.2⟩
    · exact fun i y a z b ex h h' => B.once i y a z b ex h.2 h'.2
    · exact fun _ _ _ _ _ _ _ _ _ h => h.2
    · exact fun y q i h => ⟨y, q, h.2⟩
    · rintro y q i hy ⟨ne, h⟩
      have hy' : ((Op.clear x).before live).testBit y = true := by
        simp only [Op.before]
        rw [cut_bit, bit_one]
        simp [hy, Ne.symm ne]
      refine ⟨y, q, hy', h, fun j l hj lab m c => ?_⟩
      simp only [Op.after]
      rw [row_drop _ ne, row_cut, cut_bit, m]
      simp only [Bool.true_and, Bool.not_eq_true']
      refine Bool.eq_false_iff.2 fun z => ?_
      have li := B.old _ _ _ h
      have lt : j < s.next := Nat.lt_of_le_of_lt (B.tree.up li hj).1 li
      have lab : (s.ref j).lab = some l := lab
      rcases c with e | ⟨o, u, a, lo, e, ex, no, ho⟩
      · cases er : (s.ref j).reg with
        | loc v =>
          obtain ⟨l', n, h1, h2, h3, _⟩ := B.root j v lt e er
          rw [lab] at h1
          cases h1
          have := loansBy_bit h2 z
          simp [h3] at this
        | out v =>
          obtain ⟨n, h2, _, h3⟩ := B.others j v l lt e er lab
          have := loansBy_bit h2 z
          simp [h3] at this
      · obtain ⟨l', n, b, h1, h2, h3, _⟩ :=
          B.kids j o u a lt lo e ex (V.good y q i j hy' h hj) ho
        rw [lab] at h1
        cases h1
        have := loansBy_bit h2 z
        simp [h3] at this
        exact no this

theorem keep_hand {x} (B : Base t s) (V : Lives k.rows ((Op.hand x).before live) s)
    (f : (Op.hand x).fine t k live = true) (a : Act (.hand x) s s') :
    Base t s' ∧ Lives (k.rows.setIfInBounds x 0) live s' ∧ Pool (row k.rows x) s' := by
  simp only [Op.fine] at f
  have hx : ((Op.hand x).before live).testBit x = true := (bit_with _ _ _).2 (.inr rfl)
  cases a with
  | hand =>
    have calm' : ∀ y q i j, ((Op.hand x).before live).testBit y = true → s.held y q i →
        j ∈ (s.ref i).chain → ¬ Taken s (s.held x) j := fun y q i j hy hi hj =>
      calmTaken B V hy hx hi hj (fun a o h => ⟨h, by cases a <;> simp [meets]⟩)
        fun l n h1 h2 => free_bit f hy h1 h2
    have B' := B.break (Taken s (s.held x)) fun _ => taken_bound
    refine ⟨B'.shift _ ?_ ?_ ?_, (V.break calm').shift _ ?_ ?_, ?_⟩
    · exact fun y q i h => ⟨y, q, h.2⟩
    · exact fun i y a z b ex h h' => B.once i y a z b ex h.2 h'.2
    · exact fun _ _ _ _ _ _ _ _ _ h => h.2
    · exact fun y q i h => ⟨y, q, h.2⟩
    · exact fun y q i hy h => ⟨y, q, (bit_with _ _ _).2 (.inl hy), h.2, fun _ _ _ _ m _ => by
        rw [row_drop _ h.1]; exact m⟩
    · constructor
      · exact fun o ⟨q, h⟩ => ⟨B.old _ _ _ h, Nat.le_refl _⟩
      · exact fun o j ⟨q, h⟩ hj b => b.elim (V.good x q o j hx h hj) (calm' x q o j hx h hj)
      · rintro o j l ⟨q, h⟩ hj lab c
        refine V.labs x q o j l hx h hj lab ?_
        rcases c with c | ⟨u, z, a, lt, e, ex, ho⟩
        · exact .inl c
        · exact .inr ⟨u, z, a, lt, e, ex, ho.2⟩
      · exact fun o y q ⟨q', h⟩ ex h' => h'.1 (B.once o _ _ _ _ ex h'.2 h).1
      · intro o j ⟨q, h⟩ hj b er m n
        have lo := B.old _ _ _ h
        have hj : j < s.next := hj
        have er : (s.ref j).reg = (s.ref o).reg := er
        have m : meets (s.ref o).path (s.ref j).path = true := m
        have n : j ∉ (s.ref o).chain := n
        have so : (s.ref o).excl = false := by
          cases ex : (s.ref o).excl
          · rfl
          · exact absurd (.inr ⟨q, o, h, ex, hj, er, m, .inl rfl, n⟩) b
        refine ⟨?_, so⟩
        by_cases oj : o ∈ (s.ref j).chain
        · cases ex : (s.ref j).excl
          · exact ex
          · have := (B.tree.up hj oj).2.2.2.1 ex
            simp [so] at this
        · exact (B.apart o j lo hj (V.good x q o o hx h (B.tree.self lo)) (fun x => b (.inl x))
            er.symm m oj n).2

theorem keep_outer {d l R P L} (I : Inv t R P L s) (hd : (row R d).testBit l = true)
    (hl : ∃ n, t[l]? = some n ∧ n.outer = true ∧ n.place.deref = none) (a : Act (.outer d l) s s') :
    Base t s' ∧ Lives R L s' ∧ ∀ i, ¬ s'.pool i := by
  cases a with
  | outer q a w =>
    have B := I.base.free
    refine ⟨B.add (.inl rfl) ?_ ?_ ?_ ?_ ?_, Lives.add B I.lives.free (fun _ _ _ m => m) ?_ ?_,
      fun _ => id⟩
    · intro n e
      cases e
      exact Nat.le_refl _
    · intro x _ e
      cases e
    · intro _ l' _ _ e
      cases e
      exact hl
    · intro j hj _ er
      exact absurd (I.base.far j _ hj er) (by simp)
    · intro o x q lt e _ _
      have := B.tree.self lt
      have e : [s.next] = s.next :: (s.ref o).chain := e
      have e' : (s.ref o).chain = [] := (List.cons.inj e).2.symm
      have this : o ∈ (s.ref o).chain := this
      simp [e'] at this
    · exact fun _ j hj => .inl (List.mem_singleton.1 hj)
    · intro l e
      cases e
      exact hd

theorem keep_give {d R P L} (I : Inv t R P L s)
    (all : ∀ l, P.testBit l = true → (row R d).testBit l = true) (a : Act (.give d) s s') :
    Inv t R P L s' := by
  obtain ⟨B, V, Q⟩ := I
  cases a with
  | @give _ _ o q a w ho hw own =>
    have lo : o < s.next := Nat.lt_of_lt_of_le (Q.old o ho).1 (Q.old o ho).2
    have only : ∀ u x p, s.next :: (s.ref o).chain = s.next :: (s.ref u).chain → u < s.next →
        (s.ref u).excl = true → ¬ s.held x p u := by
      intro u x p e lt ex h
      have e : (s.ref o).chain = (s.ref u).chain := (List.cons.inj e).2
      have x1 := (B.tree.up lt (e ▸ B.tree.self lo)).1
      have x2 := (B.tree.up lo (e ▸ B.tree.self lt)).1
      obtain rfl : u = o := by omega
      exact Q.gone u x p ho ex h
    refine ⟨B.add ?_ ?_ ?_ ?_ ?_ ?_, Lives.add B V (fun _ _ _ m => m) ?_ ?_, ?_⟩
    · exact .inr ⟨o, a, lo, rfl, rfl, rfl, hw⟩
    · exact fun n e => Nat.le_of_lt (B.far o n lo e)
    · intro x e _
      have := B.tree.self lo
      have e : s.next :: (s.ref o).chain = [s.next] := e
      simp at e
      simp [e] at this
    · intro _ _ _ _ e
      cases e
    · intro j hj b er m n
      have n' : j ∉ (s.ref o).chain := fun h => n (List.mem_cons_of_mem _ h)
      by_cases h : s.start ≤ j
      · exact own j h hj b er m
      · obtain ⟨x, y⟩ := Q.apart o j ho (by omega) b er
          (by rw [meets_symm] at m ⊢; exact meets_whole m) n'
        refine ⟨?_, x⟩
        cases w
        · rfl
        · simp [hw rfl] at y
    · exact fun u x p lt e ex h => absurd h (only u x p e lt ex)
    · intro _ j hj
      rcases List.mem_cons.1 hj with rfl | hj
      · exact .inl rfl
      · exact .inr ⟨Nat.lt_of_le_of_lt (B.tree.up lo hj).1 lo, Q.good o j ho hj,
          fun l h c => all l (Q.labs o j l ho hj h c)⟩
    · intro l e
      cases e
    · have lt : ∀ u, s.pool u → u < s.next := fun u h =>
        Nat.lt_of_lt_of_le (Q.old u h).1 (Q.old u h).2
      constructor
      · exact fun u h => ⟨(Q.old u h).1, Nat.le_succ_of_le (Q.old u h).2⟩
      · intro u j h hj
        rw [ref_old (lt u h)] at hj
        exact Q.good u j h hj
      · intro u j l h hj lab c
        rw [ref_old (lt u h)] at hj
        have lj := Nat.lt_of_le_of_lt (B.tree.up (lt u h) hj).1 (lt u h)
        rw [ref_old lj] at lab
        exact Q.labs u j l h hj lab (counts_old lj c)
      · intro u x p h ex h'
        rw [ref_old (lt u h)] at ex
        rcases h' with h' | ⟨_, _, e⟩
        · exact Q.gone u x p h ex h'
        · exact absurd (lt u h) (by omega)
      · intro u j h hj b er m n
        have hj : j < s.start := hj
        have lj := Nat.lt_of_lt_of_le hj (Q.old u h).2
        rw [ref_old (lt u h)] at er m n ⊢
        rw [ref_old lj] at er m ⊢
        exact Q.apart u j h hj b er m n

end Melo
