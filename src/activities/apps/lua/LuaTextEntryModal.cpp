#include "LuaTextEntryModal.h"

#include "Memory.h"
#include "activities/Activity.h"
#include "activities/util/KeyboardEntryActivity.h"

namespace ink {
bool openTextEntryModal(Activity& activity, GfxRenderer& renderer, MappedInputManager& input,
                        const std::shared_ptr<TextEntrySession>& session) {
  TextEntryRequest request;
  if (!session || !session->take(request)) return false;
  const auto mode = request.mode == "url"        ? InputType::Url
                    : request.mode == "password" ? InputType::Password
                                                 : InputType::Text;
  auto keyboard =
      makeUniqueNoThrow<KeyboardEntryActivity>(renderer, input, request.title, request.value, request.limit, mode);
  if (!keyboard) {
    session->cancel(request.id);
    activity.requestUpdate();
    return true;
  }
  // A callback never captures activity/runner/VM. Invalidation is monotonic and
  // request IDs prevent a delayed completion from resolving a newer edit.
  std::weak_ptr<TextEntrySession> owner = session;
  activity.startActivityForResult(std::move(keyboard), [owner, id = request.id](const ActivityResult& result) {
    if (auto session = owner.lock()) {
      const auto* value = std::get_if<KeyboardResult>(&result.data);
      session->complete(id, result.isCancelled || !value, value ? value->text : std::string{});
    }
  });
  return true;
}
}  // namespace ink