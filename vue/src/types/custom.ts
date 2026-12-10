import type { IMessageDevice, IMessageSettings, TypeConstMessage, TypeKEYS } from './protocol';

export type TMyTypeKEYS = (TypeKEYS & {}) | 'DEVICE';

interface IKeyMessageDevice {
  key: Extract<TMyTypeKEYS, 'DEVICE'>;
  object?: IMessageDevice | Partial<IMessageDevice>;
}

export type TTypeMessage = (TypeConstMessage & {}) | IKeyMessageDevice;

export interface IMyMessageSettings extends IMessageSettings {
  EthIp?: [];
  EthSubnet?: [];
  EthGateway?: [];
  EthDns?: [];
}
