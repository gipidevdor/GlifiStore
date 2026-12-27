#include "glifistore/concurrency/immutable_publication.hpp"

using Publication = glifistore::concurrency::ImmutablePublication<int>;

[[nodiscard]] glifistore::Result<std::shared_ptr<const int>> acquire(const Publication& publication) {
    return publication.snapshot();
}
