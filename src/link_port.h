#ifndef SRC_LINK_PORT_H_
#define SRC_LINK_PORT_H_

/* The entity link to Home Assistant on USART2 (the WiFi module port). */

/* Call after data_init(). */
void link_port_init(void);

/* Handle received requests and the link state. Call on every main loop
 * pass. */
void link_port_poll(void);

#endif /* SRC_LINK_PORT_H_ */
