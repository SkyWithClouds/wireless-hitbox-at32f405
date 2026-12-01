/* Called by main with OTGHS masked and the originating SETUP still current. */
void auth_finish_ep0(const uint8_t *data,int length)
{
    if(length<0){
        g_usbd_core[0].ep0_next_state=USBD_EP0_STATE_SETUP;
        usbd_ep_set_stall(0,USB_CONTROL_IN_EP0);
        return;
    }
    uint8_t *buf=g_usbd_core[0].req_data;
    memcpy(buf,data,(size_t)length);
    g_usbd_core[0].ep0_data_buf=buf;
    g_usbd_core[0].ep0_data_buf_len=g_usbd_core[0].ep0_data_buf_residue=length;
    g_usbd_core[0].ep0_next_state=length?USBD_EP0_STATE_IN_DATA:USBD_EP0_STATE_IN_STATUS;
    usbd_ep_start_write(0,USB_CONTROL_IN_EP0,buf,length);
}
