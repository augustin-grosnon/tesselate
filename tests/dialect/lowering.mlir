tsl.class @A {ancestors = [], fields = ["A.x"], layout = !llvm.struct<"class.A", (i64, i64)>, methods = {"speak()" = @"A.speak()"}}
tsl.class @B {ancestors = [], fields = ["B.y"], layout = !llvm.struct<"class.B", (i64, i64)>, methods = {}}
tsl.class @C {ancestors = [@A, @B], fields = ["A.x", "B.y", "C.z"], layout = !llvm.struct<"class.C", (i64, i64, i64, i64)>, methods = {"speak()" = @"C.speak()"}}

func.func @"A.speak()"(%self: !llvm.ptr) -> i64 {
  %0 = arith.constant 1 : i64
  return %0 : i64
}

func.func @"C.speak()"(%self: !llvm.ptr) -> i64 {
  %0 = arith.constant 3 : i64
  return %0 : i64
}

// CHECK-NOT: tsl.

// CHECK-LABEL: func.func @first
// CHECK-NOT: llvm.load
// CHECK: llvm.getelementptr %{{.*}}[0, 1] : (!llvm.ptr) -> !llvm.ptr, !llvm.struct<"class.A"
func.func @first(%object: !llvm.ptr) -> !llvm.ptr {
  %0 = tsl.field_addr %object, @A, "A.x" : !llvm.ptr -> !llvm.ptr
  return %0 : !llvm.ptr
}

// CHECK-LABEL: func.func @id
// CHECK: arith.constant 3 : i64
func.func @id() -> i64 {
  %0 = tsl.class_id @C
  return %0 : i64
}

// CHECK-LABEL: func.func @second
// CHECK: %[[ID:.*]] = llvm.load %{{.*}} : !llvm.ptr -> i64
// CHECK: arith.cmpi eq, %[[ID]]
// CHECK: arith.select
func.func @second(%object: !llvm.ptr) -> !llvm.ptr {
  %0 = tsl.field_addr %object, @B, "B.y" : !llvm.ptr -> !llvm.ptr
  return %0 : !llvm.ptr
}

// CHECK-LABEL: func.func @speak
// CHECK: call @"dispatch.A.speak()"
func.func @speak(%object: !llvm.ptr) -> i64 {
  %0 = tsl.dispatch @A, "speak()"(%object) : (!llvm.ptr) -> i64
  return %0 : i64
}

// CHECK-LABEL: func.func @print
// CHECK: llvm.call @tsl_write_int
// CHECK: llvm.call @tsl_write_text
// CHECK: llvm.call @tsl_write_newline
func.func @print(%value: i64) {
  tsl.write %value : i64
  tsl.write_text "!"
  tsl.newline
  return
}

// CHECK-LABEL: func.func private @"dispatch.A.speak()"
// CHECK: cf.switch %{{.*}} : i64, [
// CHECK-NEXT: default: ^[[DEFAULT:.*]],
// CHECK-NEXT: 3: ^
// CHECK: call @"A.speak()"
// CHECK: call @"C.speak()"
