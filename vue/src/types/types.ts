import type { IDashboardItem, IDialog, IMenuItem, INotification, IPackage, ISuggestion } from 'vuesp-components/types';
import type { IDevice, IDiscovery, IEvent, IInfo, IMessage, IPort, IProgress, ISettings, ICamera, TKey } from '@/generated/protocol';
import type { IScriptConstants } from 'vuesp-components/script/core';

export type { TMessage } from '@/generated/protocol';

export type TSend = (key: TKey | number, object?: object) => void;



export interface IAppStore {
  menu: IMenuItem[];
  dashboard: IDashboardItem[];
  suggestions: ISuggestion[];
  constants: IScriptConstants;
  theme: string;
  dialog: IDialog;
  dialogInfo: boolean;
  pkg: IPackage;
  notifications: INotification[];
}


export interface IWebSocket {
  socket: WebSocket | null;
  pingClient: number;
  pingDevice: number;
  isInit: boolean;
  infoLoaded: boolean;
}


export interface IWebSocketStore {
  settings: ISettings;
  main: IStateMain;
  progress: IProgress;
  message: IMessage;
}

export interface IStateMain {
  discovery: Record<string, IDiscovery>;
  info: IInfo;
  ports: Record<string, IPort>;
  device: IDevice;
  camera: ICamera;
  event: IEvent;
  slots: Record<number, IMessage>;
}
