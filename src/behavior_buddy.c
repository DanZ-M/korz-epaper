/* korz-epaper: &buddy <command>, see include/dt-bindings/korz/buddy.h. Built in every configuration:
 * with the buddy switched off the key does nothing and the build still works. */
#define DT_DRV_COMPAT korz_behavior_buddy

#include <zephyr/device.h>
#include <drivers/behavior.h>
#include <zmk/behavior.h>
#include <korz/buddy.h>

#if DT_HAS_COMPAT_STATUS_OKAY(DT_DRV_COMPAT)

static int on_pressed(struct zmk_behavior_binding *binding, struct zmk_behavior_binding_event event)
{
	korz_buddy_command(binding->param1);
	return ZMK_BEHAVIOR_OPAQUE;
}

static int on_released(struct zmk_behavior_binding *binding, struct zmk_behavior_binding_event event)
{
	return ZMK_BEHAVIOR_OPAQUE;
}

static const struct behavior_driver_api buddy_api = {
	.binding_pressed = on_pressed,
	.binding_released = on_released,
};

#define BUDDY_INST(n)                                                                              \
	BEHAVIOR_DT_INST_DEFINE(n, NULL, NULL, NULL, NULL, POST_KERNEL,                            \
				CONFIG_KERNEL_INIT_PRIORITY_DEFAULT, &buddy_api);

DT_INST_FOREACH_STATUS_OKAY(BUDDY_INST)

#endif
