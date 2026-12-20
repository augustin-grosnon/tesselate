// expected-error @+1 {{layout has 2 elements for 0 fields and the class id}}
tsl.class @A {ancestors = [], fields = [], layout = !llvm.struct<"class.A", (i64, i64)>, methods = {}}

// -----

// expected-error @+1 {{layout must start with the i64 class id}}
tsl.class @A {ancestors = [], fields = ["A.x"], layout = !llvm.struct<"class.A", (f64, i64)>, methods = {}}

// -----

tsl.class @A {ancestors = [], fields = ["A.x"], layout = !llvm.struct<"class.A", (i64, i64)>, methods = {}}

func.func @read(%object: !llvm.ptr) -> !llvm.ptr {
  // expected-error @+1 {{class A has no field A.y}}
  %0 = tsl.field_addr %object, @A, "A.y" : !llvm.ptr -> !llvm.ptr
  return %0 : !llvm.ptr
}

// -----

func.func @read(%object: !llvm.ptr) -> !llvm.ptr {
  // expected-error @+1 {{refers to unknown class @B}}
  %0 = tsl.field_addr %object, @B, "B.x" : !llvm.ptr -> !llvm.ptr
  return %0 : !llvm.ptr
}

// -----

tsl.class @A {ancestors = [], fields = [], layout = !llvm.struct<"class.A", (i64)>, methods = {}}

func.func @call(%object: !llvm.ptr) {
  // expected-error @+1 {{class A has no method speak()}}
  tsl.dispatch @A, "speak()"(%object) : (!llvm.ptr) -> ()
  return
}

// -----

func.func @id() -> i64 {
  // expected-error @+1 {{refers to unknown class @A}}
  %0 = tsl.class_id @A
  return %0 : i64
}
