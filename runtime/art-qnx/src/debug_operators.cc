/* QNX definitions for ART enum stream operators referenced by runtime logs. */
#include <ostream>

#include "arch/instruction_set.h"
#include "base/unix_file/fd_file.h"
#include "gc/weak_root_state.h"
#include "gc/space/space.h"
#include "gc/collector_type.h"
#include "gc/allocator_type.h"
#include "gc/collector/gc_type.h"
#include "gc/allocator/rosalloc.h"
#include "profiler_options.h"
#include "stack.h"
#include "dex_file.h"
#include "debugger.h"
#include "gc_root.h"
#include "image.h"
#include "indirect_reference_table.h"
#include "instrumentation.h"
#include "invoke_type.h"
#include "jdwp/jdwp.h"
#include "jdwp/jdwp_constants.h"
#include "verifier/method_verifier.h"
#include "lock_word.h"
#include "mirror/class.h"
#include "oat.h"
#include "thread_state.h"

namespace art {

std::ostream& operator<<(std::ostream& os, const ThreadState& rhs) {
  return os << "ThreadState[" << static_cast<int>(rhs) << "]";
}

std::ostream& operator<<(std::ostream& os, const InvokeType& rhs) {
  return os << "InvokeType[" << static_cast<int>(rhs) << "]";
}

std::ostream& operator<<(std::ostream& os, const IndirectRefKind& rhs) {
  return os << "IndirectRefKind[" << static_cast<int>(rhs) << "]";
}

std::ostream& operator<<(std::ostream& os, const ImageHeader::ImageMethod& rhs) {
  return os << "ImageMethod[" << static_cast<int>(rhs) << "]";
}

std::ostream& operator<<(std::ostream& os, const ImageHeader::ImageSections& rhs) {
  return os << "ImageSections[" << static_cast<int>(rhs) << "]";
}

std::ostream& operator<<(std::ostream& os, const DeoptimizationRequest::Kind& rhs) {
  return os << "DeoptKind[" << static_cast<int>(rhs) << "]";
}

std::ostream& operator<<(std::ostream& os, const InstructionSet& rhs) {
  return os << "InstructionSet[" << static_cast<int>(rhs) << "]";
}

std::ostream& operator<<(std::ostream& os, const RootType& rhs) {
  return os << "RootType[" << static_cast<int>(rhs) << "]";
}

std::ostream& operator<<(std::ostream& os, const OatClassType& rhs) {
  return os << "OatClassType[" << static_cast<int>(rhs) << "]";
}

std::ostream& operator<<(std::ostream& os, const ProfileDataType& rhs) {
  return os << "ProfileDataType[" << static_cast<int>(rhs) << "]";
}

std::ostream& operator<<(std::ostream& os, const VRegKind& rhs) {
  return os << "VRegKind[" << static_cast<int>(rhs) << "]";
}

std::ostream& operator<<(std::ostream& os,
                         const EncodedStaticFieldValueIterator::ValueType& rhs) {
  return os << "StaticFieldValueType[" << static_cast<int>(rhs) << "]";
}

std::ostream& operator<<(std::ostream& os, const LockWord::LockState& rhs) {
  return os << "LockState[" << static_cast<uint32_t>(rhs) << "]";
}

namespace instrumentation {
std::ostream& operator<<(std::ostream& os, const Instrumentation::InstrumentationEvent& rhs) {
  return os << "InstrumentationEvent[" << static_cast<int>(rhs) << "]";
}
std::ostream& operator<<(std::ostream& os, const Instrumentation::InstrumentationLevel& rhs) {
  return os << "InstrumentationLevel[" << static_cast<int>(rhs) << "]";
}
}  // namespace instrumentation

namespace verifier {
std::ostream& operator<<(std::ostream& os, const MethodVerifier::FailureKind& rhs) {
  return os << "FailureKind[" << static_cast<int>(rhs) << "]";
}
std::ostream& operator<<(std::ostream& os, const VerifyError& rhs) {
  return os << "VerifyError[" << static_cast<int>(rhs) << "]";
}
std::ostream& operator<<(std::ostream& os, const MethodType& rhs) {
  return os << "MethodType[" << static_cast<int>(rhs) << "]";
}
}  // namespace verifier

namespace JDWP {
std::ostream& operator<<(std::ostream& os, const JdwpTransportType& rhs) {
  return os << "JdwpTransportType[" << static_cast<int>(rhs) << "]";
}
std::ostream& operator<<(std::ostream& os, const JdwpTag& rhs) {
  return os << "JdwpTag[" << static_cast<int>(rhs) << "]";
}
std::ostream& operator<<(std::ostream& os, const JdwpError& rhs) {
  return os << "JdwpError[" << static_cast<int>(rhs) << "]";
}
std::ostream& operator<<(std::ostream& os, const JdwpStepDepth& rhs) {
  return os << "JdwpStepDepth[" << static_cast<int>(rhs) << "]";
}
std::ostream& operator<<(std::ostream& os, const JdwpStepSize& rhs) {
  return os << "JdwpStepSize[" << static_cast<int>(rhs) << "]";
}
std::ostream& operator<<(std::ostream& os, const JdwpTypeTag& rhs) {
  return os << "JdwpTypeTag[" << static_cast<int>(rhs) << "]";
}
std::ostream& operator<<(std::ostream& os, const JdwpModKind& rhs) {
  return os << "JdwpModKind[" << static_cast<int>(rhs) << "]";
}
std::ostream& operator<<(std::ostream& os, const JdwpSuspendPolicy& rhs) {
  return os << "JdwpSuspendPolicy[" << static_cast<int>(rhs) << "]";
}
std::ostream& operator<<(std::ostream& os, const JdwpEventKind& rhs) {
  return os << "JdwpEventKind[" << static_cast<int>(rhs) << "]";
}
std::ostream& operator<<(std::ostream& os, const JdwpThreadStatus& rhs) {
  return os << "JdwpThreadStatus[" << static_cast<int>(rhs) << "]";
}
std::ostream& operator<<(std::ostream& os, const JdwpSuspendStatus& rhs) {
  return os << "JdwpSuspendStatus[" << static_cast<int>(rhs) << "]";
}
}  // namespace JDWP

namespace mirror {
std::ostream& operator<<(std::ostream& os, const Class::Status& rhs) {
  return os << "ClassStatus[" << static_cast<int>(rhs) << "]";
}
}  // namespace mirror

namespace gc {
std::ostream& operator<<(std::ostream& os, const CollectorType& rhs) {
  return os << "CollectorType[" << static_cast<int>(rhs) << "]";
}
std::ostream& operator<<(std::ostream& os, const AllocatorType& rhs) {
  return os << "AllocatorType[" << static_cast<int>(rhs) << "]";
}
std::ostream& operator<<(std::ostream& os, const WeakRootState& rhs) {
  return os << "WeakRootState[" << static_cast<int>(rhs) << "]";
}
namespace allocator {
std::ostream& operator<<(std::ostream& os, const RosAlloc::PageMapKind& rhs) {
  return os << "PageMapKind[" << static_cast<int>(rhs) << "]";
}
}  // namespace allocator
namespace collector {
std::ostream& operator<<(std::ostream& os, const GcType& rhs) {
  return os << "GcType[" << static_cast<int>(rhs) << "]";
}
}  // namespace collector
namespace space {
std::ostream& operator<<(std::ostream& os, const SpaceType& rhs) {
  return os << "SpaceType[" << static_cast<int>(rhs) << "]";
}
std::ostream& operator<<(std::ostream& os, const GcRetentionPolicy& rhs) {
  return os << "GcRetentionPolicy[" << static_cast<int>(rhs) << "]";
}
}  // namespace space
}  // namespace gc

std::ostream& operator<<(std::ostream& os, const ProcessState& rhs) {
  return os << "ProcessState[" << static_cast<int>(rhs) << "]";
}

}  // namespace art

namespace unix_file {
std::ostream& operator<<(std::ostream& os, const FdFile::GuardState& rhs) {
  return os << "GuardState[" << static_cast<int>(rhs) << "]";
}
}  // namespace unix_file
