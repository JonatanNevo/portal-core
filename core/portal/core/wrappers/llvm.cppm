//
// Created by Jonatan Nevo on 12/11/26.
//

module;

#include <llvm/ADT/DenseMap.h>
#include <llvm/ADT/SmallSet.h>
#include <llvm/ADT/SmallString.h>
#include <llvm/ADT/SmallVector.h>
#include <llvm/ADT/StringMap.h>
#include <llvm/ADT/StringRef.h>

export module llvm;

export namespace llvm
{
using llvm::SmallVector;
using llvm::SmallVectorImpl;

using llvm::SmallString;

using llvm::SmallSet;

using llvm::DenseMap;
using llvm::DenseMapInfo;
using llvm::SmallDenseMap;

using llvm::StringMap;
using llvm::StringMapEntry;
using llvm::get;
using llvm::StringRef;

} // namespace llvm
