/- Path.lean - Paths inside a value.

   Part of the Melo project, under the MIT License.
   SPDX-License-Identifier: MIT -/

/-! Paths inside a value, and when two of them can have memory in common. -/

namespace Melo

/-- One step into a value: a field, or some element of an array or slice. -/
inductive Step
  | fld (n : Nat)
  | any
  deriving DecidableEq, Repr

abbrev Path := List Step

/-- Whether what is at the two paths of one value can overlap. -/
def meets : Path → Path → Bool
  | .fld a :: p, .fld b :: q => a == b && meets p q
  | .any :: p, .any :: q => meets p q
  | _, _ => true

theorem meets_symm (p q : Path) : meets p q = meets q p := by
  induction p generalizing q with
  | nil => cases q <;> simp [meets]
  | cons a p ih =>
    cases q with
    | nil => cases a <;> simp [meets]
    | cons b q => cases a <;> cases b <;> simp [meets, ih q, Bool.beq_comm]

/-- What overlaps a part overlaps the whole. -/
theorem meets_whole {p q r : Path} (h : meets p (q ++ r) = true) : meets p q = true := by
  induction p generalizing q with
  | nil => cases q <;> simp [meets]
  | cons a p ih =>
    cases q with
    | nil => cases a <;> simp [meets]
    | cons b q =>
      cases a <;> cases b <;> simp_all [meets]

/-- A whole overlaps its parts. -/
theorem meets_start (a p : Path) : meets a (a ++ p) = true := by
  induction a with
  | nil => simp [meets]
  | cons s a ih => cases s <;> simp_all [meets]

/-- Below the same place, only the rest of the paths counts. -/
theorem meets_below {a p q : Path} (h : meets (a ++ p) (a ++ q) = true) : meets p q = true := by
  induction a with
  | nil => simpa using h
  | cons s a ih => cases s <;> simp_all [meets]

end Melo
