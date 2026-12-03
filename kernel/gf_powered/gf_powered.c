// SPDX-License-Identifier: GPL-2.0-only
/* RAM-test only. Bounded power window independent of userspace; no TEE I/O. */
#include <linux/module.h>
#include <linux/platform_device.h>
#include <linux/of.h>
#include <linux/gpio/consumer.h>
#include <linux/regulator/consumer.h>
#include <linux/workqueue.h>
#include <linux/delay.h>
/* Configurable power window (fingerprint enrollment): default 5 s as before, maximum 180 s. */
static unsigned int window_ms = 5000;
module_param(window_ms, uint, 0444);
MODULE_PARM_DESC(window_ms, "Power window duration in ms (1000-180000)");
struct window { struct gpio_desc *en,*rst; struct regulator *rail; struct delayed_work timeout; struct mutex lock; bool on, retried; unsigned long deadline; };
static ssize_t retry_store(struct device *d, struct device_attribute *attr, const char *buf, size_t n)
{
 struct window *w=dev_get_drvdata(d); int rc=0;
 if (!sysfs_streq(buf,"pre-detect-retry")) return -EINVAL;
 if (!w) return -ENODEV;
 mutex_lock(&w->lock);
 if (!w->on || time_after_eq(jiffies+msecs_to_jiffies(10),w->deadline)) rc=-ETIMEDOUT;
 /* repeatable reset: one per photo during enrollment */
 else { w->retried=true; gpiod_set_value_cansleep(w->rst,0); usleep_range(3000,3500); gpiod_set_value_cansleep(w->rst,1); }
 mutex_unlock(&w->lock); return rc ? (ssize_t)rc : (ssize_t)n;
}
static DEVICE_ATTR_WO(retry);
static struct attribute *gf_attrs[]={&dev_attr_retry.attr,NULL}; ATTRIBUTE_GROUPS(gf);
static void stop(struct window *w){mutex_lock(&w->lock); if(w->on){gpiod_set_value_cansleep(w->rst,0);gpiod_set_value_cansleep(w->en,0);if(regulator_disable(w->rail)) pr_err("GF_WINDOW disable failed\n");else w->on=false;}mutex_unlock(&w->lock);}
static void expire(struct work_struct *wk){stop(container_of(to_delayed_work(wk),struct window,timeout));}
static void cleanup(void *arg){struct window *w=arg;cancel_delayed_work_sync(&w->timeout);stop(w);regulator_set_load(w->rail,0);regulator_set_voltage(w->rail,0,INT_MAX);}
static int probe(struct platform_device *p){struct device *d=&p->dev;struct window *w;int rc;if(!of_machine_is_compatible("oneplus,fajita"))return -ENODEV;
w=devm_kzalloc(d,sizeof(*w),GFP_KERNEL);if(!w)return -ENOMEM;mutex_init(&w->lock);INIT_DELAYED_WORK(&w->timeout,expire);
w->en=devm_gpiod_get(d,"enable",GPIOD_OUT_LOW);if(IS_ERR(w->en))return PTR_ERR(w->en);w->rst=devm_gpiod_get(d,"reset",GPIOD_OUT_LOW);if(IS_ERR(w->rst))return PTR_ERR(w->rst);w->rail=devm_regulator_get(d,"vdd");if(IS_ERR(w->rail))return PTR_ERR(w->rail);
rc=regulator_set_voltage(w->rail,3200000,3200000);if(rc)return rc;rc=devm_add_action_or_reset(d,cleanup,w);if(rc)return rc;rc=regulator_set_load(w->rail,50000);if(rc<0)return rc;rc=regulator_enable(w->rail);if(rc)return rc;platform_set_drvdata(p,w);{unsigned int ms=clamp(window_ms,1000u,180000u);w->deadline=jiffies+msecs_to_jiffies(ms);w->on=true;gpiod_set_value_cansleep(w->en,1);gpiod_set_value_cansleep(w->rst,1);schedule_delayed_work(&w->timeout,msecs_to_jiffies(ms));dev_info(d,"GF_WINDOW active ms=%u\n",ms);}return 0;}
static const struct of_device_id ids[]={{.compatible="test,fajita-gf-electric"},{}};
static struct platform_driver gf_window={.probe=probe,.driver={.name="gf-window",.of_match_table=ids,.dev_groups=gf_groups}};module_platform_driver(gf_window);MODULE_LICENSE("GPL");MODULE_DESCRIPTION("Time-bounded fajita sensor power window for RAM diagnostics");
