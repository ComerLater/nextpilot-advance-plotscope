#include "platform/instantiation/common/extensions.h"

namespace nextpilot::plotscope::instantiation {

namespace {
QVector<SingletonServiceDescriptor> &registry()
{
    static QVector<SingletonServiceDescriptor> table;
    return table;
}
} // namespace

void registerSingletonService(const QString &id, const QString &typeTag, std::shared_ptr<const IDescriptor> descriptor)
{
    SingletonServiceDescriptor d;
    d.id = id;
    d.typeTag = typeTag;
    d.descriptor = std::move(descriptor);
    registry().append(d);
}

const QVector<SingletonServiceDescriptor> &getSingletonServiceDescriptors() { return registry(); }

} // namespace nextpilot::plotscope::instantiation
