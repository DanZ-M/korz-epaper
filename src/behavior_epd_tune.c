/* korz-epaper: &epdt <what> <action>, see include/dt-bindings/korz/epd_tune.h */
#define DT_DRV_COMPAT korz_behavior_epd_tune

#include <zephyr/device.h>
#include <drivers/behavior.h>
#include <zmk/behavior.h>
#include <korz/epd_tune.h>

#if DT_HAS_COMPAT_STATUS_OKAY(DT_DRV_COMPAT)

static int on_pressed(struct zmk_behavior_binding *binding, struct zmk_behavior_binding_event event)
{
	korz_epd_tune(binding->param1, binding->param2);
	return ZMK_BEHAVIOR_OPAQUE;
}

static int on_released(struct zmk_behavior_binding *binding, struct zmk_behavior_binding_event event)
{
	return ZMK_BEHAVIOR_OPAQUE;
}

static const struct behavior_driver_api epd_tune_api = {
	.binding_pressed = on_pressed,
	.binding_released = on_released,
};

#define EPDT_INST(n)                                                                               \
	BEHAVIOR_DT_INST_DEFINE(n, NULL, NULL, NULL, NULL, POST_KERNEL,                            \
				CONFIG_KERNEL_INIT_PRIORITY_DEFAULT, &epd_tune_api);

DT_INST_FOREACH_STATUS_OKAY(EPDT_INST)

#endif
